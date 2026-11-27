#!/usr/bin/env python3
"""ut_bootloader host runner: drive receive_image() through every protocol path."""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import ut_host  # noqa: E402

NAME = "ut_bootloader"
APP_ADDRESS = 0x08008000
APP_MAX_SIZE = 480 * 1024
RESULT_MARK = 0xA5
# bl_status_t in Core/Src/bootloader.c
BL_OK, BL_ERR_TIMEOUT, BL_ERR_SIZE, BL_ERR_FLASH, BL_ERR_PROTOCOL, BL_ERR_CRC = range(6)
STATUS_NAMES = ["BL_OK", "BL_ERR_TIMEOUT", "BL_ERR_SIZE", "BL_ERR_FLASH", "BL_ERR_PROTOCOL", "BL_ERR_CRC"]


class Session:
    """One receive_image() call: collect every reply byte, then the result."""

    def __init__(self, board, tool):
        self.board, self.tool = board, tool
        self.board.ser.reset_input_buffer()
        board.write(b"R")
        self.ok = self.reply(2) == tool.ACK

    def reply(self, timeout):
        b = self.board.read_exact(1, timeout)
        return b[0] if b else None

    def header(self, size, corrupt=False):
        frame = bytearray(self.tool.with_crc(struct.pack("<I", size)))
        if corrupt:
            frame[-1] ^= 0x01
        self.board.write(bytes(frame))
        return self.reply(20)  # erase of large images takes seconds

    def chunk(self, data, corrupt=False, partial=False):
        frame = bytearray(self.tool.with_crc(data))
        if corrupt:
            frame[10] ^= 0x40
        if partial:
            frame = frame[:100]
        self.board.write(bytes(frame))
        return self.reply(7)  # MCU waits up to 5 s for a full frame

    def done(self, image, wrong_byte=False, wrong_crc=False):
        crc = self.tool.crc32_hw(image) ^ (1 if wrong_crc else 0)
        self.board.write(bytes([0xD1 if wrong_byte else self.tool.DONE]) + struct.pack("<I", crc))
        return self.reply(3)

    def result(self, timeout=8):
        b = self.board.read_exact(2, timeout)
        if len(b) == 2 and b[0] == RESULT_MARK:
            return b[1]
        return None


def name(st):
    return STATUS_NAMES[st] if st is not None and st < len(STATUS_NAMES) else repr(st)


def padded(data):
    return data + b"\xff" * (-len(data) % 256)


def flash_crc(board, length):
    board.write(b"F" + struct.pack("<II", APP_ADDRESS, length))
    reply = board.read_exact(4, 3)
    return struct.unpack("<I", reply)[0] if len(reply) == 4 else None


def main():
    args = ut_host.parse_args(NAME, __doc__)
    tool = ut_host.load_host_tool()
    board = ut_host.Board(NAME, args)
    r = ut_host.Results()
    rng = random.Random(446)
    ACK, NAK = tool.ACK, tool.NAK

    def send_all(s, image):
        return all(s.chunk(image[i:i + 256]) == ACK for i in range(0, len(image), 256))

    # 1. app_is_valid() on target
    r.add_target(*board.run_text(b"V", timeout=30))

    # 2. Normal session; image not a multiple of 256 -> host pads with 0xFF
    raw = bytes(rng.getrandbits(8) for _ in range(1000))
    image = padded(raw)
    s = Session(board, tool)
    h = s.header(len(image))
    c = send_all(s, image)
    d = s.done(image)
    st = s.result()
    r.check("session_ok", s.ok and h == ACK and c and d == ACK and st == BL_OK,
            f"start={s.ok} header={h} chunks={c} done={d} result={name(st)}")
    r.check("session_ok_flash_content", flash_crc(board, len(image)) == tool.crc32_hw(image))

    # 3. Header errors
    s = Session(board, tool)
    r.check("header_bad_crc_nak", s.header(len(image), corrupt=True) == NAK and s.result() == BL_ERR_CRC)
    s = Session(board, tool)
    r.check("header_size_zero_nak", s.header(0) == NAK and s.result() == BL_ERR_SIZE)
    s = Session(board, tool)
    r.check("header_oversize_nak", s.header(APP_MAX_SIZE + 4) == NAK and s.result() == BL_ERR_SIZE)
    s = Session(board, tool)
    st = s.result(timeout=8)  # send nothing: 5 s header timeout, no reply byte
    r.check("header_timeout", st == BL_ERR_TIMEOUT, f"result={name(st)}")

    # 4. Max size header is accepted (full 480 KB erase), then abort with a bad DONE
    s = Session(board, tool)
    h = s.header(APP_MAX_SIZE)
    r.check("header_max_size_ack", h == ACK, f"header={h}")
    # No chunks: each 5 s chunk timeout is NAKed, the 5th NAK ends the session (~25 s)
    naks = [s.reply(7) for _ in range(5)]
    st = s.result()
    r.check("chunk_timeout_gives_up_after_retries", naks == [NAK] * 5 and st == BL_ERR_TIMEOUT,
            f"replies={naks} result={name(st)}")

    # 5. Chunk errors are NAKed and the resend is accepted
    image = padded(bytes(rng.getrandbits(8) for _ in range(512)))
    s = Session(board, tool)
    h = s.header(len(image))
    bad = s.chunk(image[:256], corrupt=True)
    resend = s.chunk(image[:256])
    part = s.chunk(image[256:], partial=True)
    resend2 = s.chunk(image[256:])
    d = s.done(image)
    st = s.result()
    r.check("chunk_bad_crc_nak_then_resend_ack", h == ACK and bad == NAK and resend == ACK,
            f"header={h} bad={bad} resend={resend}")
    r.check("chunk_partial_nak_then_resend_ack", part == NAK and resend2 == ACK, f"partial={part} resend={resend2}")
    r.check("chunk_errors_session_completes", d == ACK and st == BL_OK, f"done={d} result={name(st)}")
    r.check("chunk_errors_flash_content", flash_crc(board, len(image)) == tool.crc32_hw(image))

    # 6. Five bad chunks in a row end the session
    s = Session(board, tool)
    s.header(256)
    naks = [s.chunk(image[:256], corrupt=True) for _ in range(5)]
    st = s.result()
    r.check("chunk_max_retries", naks == [NAK] * 5 and st == BL_ERR_TIMEOUT, f"replies={naks} result={name(st)}")

    # 7. DONE errors
    s = Session(board, tool)
    s.header(len(image))
    send_all(s, image)
    r.check("done_wrong_byte_nak", s.done(image, wrong_byte=True) == NAK and s.result() == BL_ERR_PROTOCOL)
    s = Session(board, tool)
    s.header(len(image))
    send_all(s, image)
    r.check("done_wrong_image_crc_nak", s.done(image, wrong_crc=True) == NAK and s.result() == BL_ERR_CRC)

    r.finish()


if __name__ == "__main__":
    main()
