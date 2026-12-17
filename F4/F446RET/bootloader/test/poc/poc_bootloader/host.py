#!/usr/bin/env python3
"""Write an application image to 0x08008000 through ST-Link, then reset the board.

Usage: python3 host.py <app.bin>
The application must be linked at 0x08008000.
"""
import subprocess
import sys

APP_ADDRESS = "0x08008000"

if len(sys.argv) != 2:
    sys.exit(__doc__)
subprocess.run(["STM32_Programmer_CLI", "-c", "port=SWD", "freq=4000",
                "-w", sys.argv[1], APP_ADDRESS, "-v", "-rst"], check=True)
