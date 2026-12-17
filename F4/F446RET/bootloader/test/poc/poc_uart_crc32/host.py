#!/usr/bin/env python3
"""Send a file (or 1000 demo bytes) to poc_uart_crc32.

Usage: python3 host.py [file] [--port /dev/ttyACM0]
"""
import argparse
import struct
import sys

import serial

START, DONE, ACK, NAK = 0x7F, 0xD0, 0x79, 0x1F
CHUNK_SIZE = 256
MAX_RETRY = 5


def crc32_hw(data):
    """Same result as the STM32 CRC unit: polynomial 0x04C11DB7, start 0xFFFFFFFF,
    fed with little-endian 32-bit words."""
    crc = 0xFFFFFFFF
    for (word,) in struct.iter_unpack("<I", data):
        crc ^= word
        for _ in range(32):
            #  ternary operator (conditional expression)
            #  if bit 31 of crc is set, shift left and xor with polynomial, else just shift left
            crc = ((crc << 1) ^ 0x04C11DB7 if crc & 0x80000000 else crc << 1) & 0xFFFFFFFF
    return crc


def with_crc(data):
    return data + struct.pack("<I", crc32_hw(data))


def send(ser, name, data):
    """Send data and return True if the MCU answered ACK."""
    ser.write(data)
    reply = ser.read(1)
    print(f"{name:12} {len(data):4} bytes -> {({bytes([ACK]): 'ACK', bytes([NAK]): 'NAK'}).get(reply, reply)}")
    return reply == bytes([ACK])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file", nargs="?")
    ap.add_argument("--port", default="/dev/ttyACM0")
    args = ap.parse_args()

    # If no binary provided, use a demo pattern of 1000 bytes (0, 1, 2, ..., 255, 0, 1, ...)
    data = open(args.file, "rb").read() if args.file else bytes(i % 256 for i in range(1000))
    size = len(data)
    data += b"\xff" * (-size % CHUNK_SIZE)  # the last chunk must be full

    ser = serial.Serial(args.port, 115200, timeout=6)
    ser.reset_input_buffer()

    # Step 1 and 2: wake the MCU up, announce the size
    if not send(ser, "START", bytes([START])):
        sys.exit("no answer: is poc_uart_crc32 running on the board?")
    if not send(ser, "size", with_crc(struct.pack("<I", size))):
        sys.exit("size refused")

    # Step 3: chunks, sent again on NAK
    for pos in range(0, len(data), CHUNK_SIZE):
        frame = with_crc(data[pos:pos + CHUNK_SIZE])
        if not any(send(ser, f"chunk {pos // CHUNK_SIZE}", frame) for _ in range(MAX_RETRY)):
            sys.exit("too many errors")

    # Step 4: CRC of everything
    if not send(ser, "DONE", bytes([DONE]) + struct.pack("<I", crc32_hw(data))):
        sys.exit("data on the MCU differs")
    print("transfer complete")


if __name__ == "__main__":
    main()
