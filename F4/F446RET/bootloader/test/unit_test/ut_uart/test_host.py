#!/usr/bin/env python3
"""ut_uart host runner: exercise uart_send/uart_recv/uart_drain of the bootloader with the MCU."""
import os
import random
import struct
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import ut_host  # noqa: E402

NAME = "ut_uart"
HAL_OK, HAL_TIMEOUT = 0, 3


def echo(board, data):
    board.write(b"E" + struct.pack("<H", len(data)))
    board.write(data)
    status = board.read_exact(1, 3)
    if status != bytes([HAL_OK]):
        return status, b""
    return status, board.read_exact(len(data), 3)


def timeout_case(board, tmo, want_len, send):
    board.write(b"T" + struct.pack("<HH", tmo, want_len))
    if board.read_exact(1, 2) != b"A":
        return None, None
    board.write(send)
    reply = board.read_exact(5, tmo / 1000 + 2)
    if len(reply) != 5:
        return None, None
    return reply[0], struct.unpack("<I", reply[1:])[0]


def main():
    args = ut_host.parse_args(NAME, __doc__)
    board = ut_host.Board(NAME, args)
    results = ut_host.Results()
    rng = random.Random(446)

    # uart_recv + uart_send round trip, including a full 260-byte chunk frame
    for n in (1, 4, 8, 260, 512):
        data = bytes(rng.getrandbits(8) for _ in range(n))
        status, back = echo(board, data)
        results.check(f"echo_{n}_bytes", status == bytes([HAL_OK]) and back == data,
                      f"status={status!r} got {len(back)} bytes")

    # uart_send keeps byte order and loses nothing
    board.write(b"S")
    results.check("send_ramp_256", board.read_exact(256, 3) == bytes(range(256)))

    # uart_recv timeout: only part of the data arrives
    st, ms = timeout_case(board, 200, 4, b"\x01\x02")
    results.check("recv_partial_times_out", st == HAL_TIMEOUT and ms is not None and 190 <= ms <= 260,
                  f"status={st} elapsed={ms} ms")
    st, ms = timeout_case(board, 200, 4, b"")
    results.check("recv_nothing_times_out", st == HAL_TIMEOUT and ms is not None and 190 <= ms <= 260,
                  f"status={st} elapsed={ms} ms")
    st, ms = timeout_case(board, 2000, 4, b"\x01\x02\x03\x04")
    results.check("recv_complete_before_timeout", st == HAL_OK and ms is not None and ms < 200,
                  f"status={st} elapsed={ms} ms")

    # uart_drain drops a burst and returns once the line is quiet; next byte is clean
    board.write(b"D" + struct.pack("<H", 50))
    ok = board.read_exact(1, 2) == b"A"
    t0 = time.monotonic()
    board.write(bytes(rng.getrandbits(8) for _ in range(200)))  # ~17 ms on the wire
    reply = board.read_exact(5, 3)
    ok = ok and len(reply) == 5 and reply[0:1] == b"Z"
    drain_ms = struct.unpack("<I", reply[1:])[0] if ok else None
    board.write(b"\x5a")
    tail = board.read_exact(2, 2)
    results.check("drain_discards_burst", ok and tail == bytes([HAL_OK, 0x5A]),
                  f"drain={drain_ms} ms tail={tail!r} host_wait={time.monotonic() - t0:.2f}s")
    results.check("drain_waits_for_quiet_line", drain_ms is not None and drain_ms >= 50,
                  f"drain={drain_ms} ms")

    # uart_recv clears an RX overrun and returns the next fresh byte
    board.write(b"O")
    ok = board.read_exact(1, 2) == b"A"
    board.write(bytes(range(0x10, 0x30)))  # MCU is not reading: overrun
    ok = ok and board.read_exact(1, 2) == b"R"
    board.write(b"\x5a")
    tail = board.read_exact(3, 2)
    results.check("overrun_happened", ok and len(tail) == 3 and tail[2] == 1, f"tail={tail!r}")
    results.check("recv_recovers_after_overrun", ok and tail[:2] == bytes([HAL_OK, 0x5A]), f"tail={tail!r}")

    results.finish()


if __name__ == "__main__":
    main()
