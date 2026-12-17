#!/usr/bin/env python3
"""Start poc_flash and print what it reports.

Usage: python3 host.py [--port /dev/ttyACM0]
"""
import argparse
import sys

import serial

ap = argparse.ArgumentParser()
ap.add_argument("--port", default="/dev/ttyACM0")
args = ap.parse_args()

ser = serial.Serial(args.port, 115200, timeout=10)
ser.reset_input_buffer()
ser.write(b"g")
while True:
    line = ser.readline().decode(errors="replace").rstrip()
    if not line:
        sys.exit("no answer: is poc_flash running on the board?")
    print(line)
    if "|done" in line:
        break
