#!/usr/bin/env python3
"""Host side of the STM32F446 UART bootloader (see Core/Inc/bootloader.h).

Usage:
    python3 uart_flash.py <app.bin> [--port /dev/ttyACM0] [--reset]

Build the .bin from the app .elf with:
    arm-none-eabi-objcopy -O binary app.elf app.bin

Without --reset, press the board's RESET button after starting the script.
With --reset, the board is reset through ST-Link (STM32_Programmer_CLI).
"""
import argparse
import struct
import subprocess
import sys
import time

import serial

START, DONE, ACK, NAK = 0x7F, 0xD0, 0x79, 0x1F


def _make_table():
    table = []
    for i in range(256):
        c = i << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04C11DB7) if c & 0x80000000 else (c << 1)
        table.append(c & 0xFFFFFFFF)
    return table


_TABLE = _make_table()


def crc32_hw(data):
    """STM32 hardware CRC32: poly 0x04C11DB7, init 0xFFFFFFFF, no reflection, no final XOR.

    The unit eats 32-bit words, and the MCU (little-endian) loads each word from
    memory with its first byte as the least significant one. The bitwise-MSB-first
    CRC therefore sees the bytes of every word in reverse order.
    """
    assert len(data) % 4 == 0
    crc = 0xFFFFFFFF
    for i in range(0, len(data), 4):
        for b in reversed(data[i:i + 4]):
            crc = ((crc << 8) & 0xFFFFFFFF) ^ _TABLE[(crc >> 24) ^ b]
    return crc


def with_crc(data):
    return data + struct.pack("<I", crc32_hw(data))
CHUNK_SIZE = 256
APP_MAX_SIZE = 480 * 1024
MAX_RETRY = 5


def wait_reply(ser, timeout):
    ser.timeout = timeout
    b = ser.read(1)
    return b[0] if b else None


def connect(ser, timeout_s):
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        ser.reset_input_buffer()
        ser.write(bytes([START]))
        if wait_reply(ser, 0.1) == ACK:
            return True
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("image", help="application binary (.bin) linked at 0x08008000")
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--reset", action="store_true", help="reset the MCU via ST-Link before connecting")
    ap.add_argument("--connect-timeout", type=float, default=30.0)
    args = ap.parse_args()

    data = open(args.image, "rb").read()
    if not 0 < len(data) <= APP_MAX_SIZE:
        sys.exit(f"image size {len(data)} B is outside 1..{APP_MAX_SIZE} B")
    if len(data) % CHUNK_SIZE:
        data += b"\xff" * (CHUNK_SIZE - len(data) % CHUNK_SIZE)
    size = len(data)
    chunks = size // CHUNK_SIZE

    with serial.Serial(args.port, args.baud, timeout=1) as ser:
        if args.reset:
            subprocess.run(["STM32_Programmer_CLI", "-c", "port=SWD", "-rst"],
                           check=True, stdout=subprocess.DEVNULL)
        else:
            print("Press RESET on the board...")
        if not connect(ser, args.connect_timeout):
            sys.exit("no answer from bootloader")
        print("bootloader connected")

        ser.write(with_crc(struct.pack("<I", size)))
        reply = wait_reply(ser, 20)  # sector erase can take a few seconds
        if reply != ACK:
            sys.exit(f"erase failed (reply {reply!r})")
        print(f"erased, sending {size} B in {chunks} chunks")

        t0 = time.monotonic()
        for n in range(chunks):
            chunk = data[n * CHUNK_SIZE:(n + 1) * CHUNK_SIZE]
            for attempt in range(MAX_RETRY):
                ser.write(with_crc(chunk))
                reply = wait_reply(ser, 6)
                if reply == ACK:
                    break
                if reply != NAK:
                    # No reply: we cannot tell whether the chunk was written, so stop
                    sys.exit(f"chunk {n}: no reply, aborting")
                print(f"\nchunk {n}: NAK, resending ({attempt + 1}/{MAX_RETRY})")
            else:
                sys.exit(f"chunk {n}: too many NAKs, aborting")
            print(f"\r{n + 1}/{chunks}", end="", flush=True)
        print(f"\nsent in {time.monotonic() - t0:.1f} s")

        ser.write(bytes([DONE]) + struct.pack("<I", crc32_hw(data)))
        reply = wait_reply(ser, 2)
        if reply != ACK:
            sys.exit(f"image CRC check failed (reply {reply!r}), application not started")
        print("done, application started")


if __name__ == "__main__":
    main()
