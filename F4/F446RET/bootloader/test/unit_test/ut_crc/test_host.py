#!/usr/bin/env python3
"""ut_crc host runner: MCU hardware CRC32 must match crc32_hw() of Core/Tools/uart_flash.py."""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import ut_host  # noqa: E402

NAME = "ut_crc"
FLASH_BASE = 0x08000000


def mcu_crc(board, data):
    board.write(b"C" + struct.pack("<H", len(data)) + data)
    reply = board.read_exact(4, 3)
    return struct.unpack("<I", reply)[0] if len(reply) == 4 else None


def main():
    args = ut_host.parse_args(NAME, __doc__)
    tool = ut_host.load_host_tool()
    board = ut_host.Board(NAME, args)
    results = ut_host.Results()

    # 1. On-target known-answer vectors
    results.add_target(*board.run_text(b"K"))

    # 2. Host and MCU agree on fixed and random buffers
    fixed = {
        "single_word": struct.pack("<I", 0x12345678),
        "zeros_256": bytes(256),
        "ones_256": b"\xff" * 256,
        "ramp_1024": bytes(i & 0xFF for i in range(1024)),
        "size_header": struct.pack("<I", 16896),
    }
    for name, data in fixed.items():
        got, want = mcu_crc(board, data), tool.crc32_hw(data)
        results.check(f"host_vs_mcu_{name}", got == want, f"mcu={got!r} host={want:#010x}")

    rng = random.Random(446)
    bad = 0
    for i in range(50):
        data = bytes(rng.getrandbits(8) for _ in range(4 * rng.randint(1, 256)))
        if mcu_crc(board, data) != tool.crc32_hw(data):
            bad += 1
            print(f"  random buffer {i}: len {len(data)} mismatch")
    results.check("host_vs_mcu_50_random_buffers", bad == 0, f"{bad} mismatches")

    # Chunk frame exactly as uart_flash.py sends it: 256 data bytes + CRC
    chunk = bytes(rng.getrandbits(8) for _ in range(256))
    frame = tool.with_crc(chunk)
    results.check("with_crc_frame_layout",
                  len(frame) == 260 and struct.unpack("<I", frame[256:])[0] == mcu_crc(board, chunk))

    # 3. Invalid lengths are refused by the test command (sanity of the harness)
    board.write(b"C" + struct.pack("<H", 3))
    results.check("rejects_len_not_multiple_of_4", board.read_exact(5, 2) == b"\xff\xff\xff\xffE")

    # 4. CRC over flash as the bootloader does for the image check: compare the
    #    test firmware's own first 4 KB in flash with the .bin file on disk
    bin_path = os.path.splitext(args.elf)[0] + ".bin"
    image = open(bin_path, "rb").read()[:4096]
    image = image[: len(image) // 4 * 4]
    board.write(b"F" + struct.pack("<II", FLASH_BASE, len(image)))
    reply = board.read_exact(4, 3)
    got = struct.unpack("<I", reply)[0] if len(reply) == 4 else None
    results.check("flash_region_crc_matches_bin", got == tool.crc32_hw(image),
                  f"mcu={got!r} host={tool.crc32_hw(image):#010x}")

    results.finish()


if __name__ == "__main__":
    main()
