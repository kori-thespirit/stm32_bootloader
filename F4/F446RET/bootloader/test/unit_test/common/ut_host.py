"""Host side helpers shared by the unit test scripts (test_host.py in each ut_*).

The test firmware prints `UT_READY <name>` after reset, then waits for a
command byte. Text test commands answer with PASS/FAIL lines and a final
`UT_END pass=<n> fail=<n>` line. Binary commands are specific to each test.
"""
import argparse
import importlib.util
import os
import subprocess
import sys
import time

import serial

# Keep __pycache__ out of Core/Tools and test/ when importing the host tool
sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
TOOL_PATH = os.path.join(PROJECT_DIR, "Core", "Tools", "uart_flash.py")


def load_host_tool():
    """Import Core/Tools/uart_flash.py (CRC and protocol constants) without copying it."""
    spec = importlib.util.spec_from_file_location("uart_flash", TOOL_PATH)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def default_elf(name):
    return os.path.join(PROJECT_DIR, "build", "test", "unit_test", name, f"{name}.elf")


def parse_args(name, description):
    ap = argparse.ArgumentParser(description=description)
    ap.add_argument("--port", default="/dev/ttyACM0")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--elf", default=default_elf(name), help="test firmware to flash")
    ap.add_argument("--no-flash", action="store_true", help="board already runs the test firmware")
    return ap.parse_args()


def run_cli(*args):
    subprocess.run(["STM32_Programmer_CLI", *args], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


class Results:
    """Collects host-side check results and on-target text results."""

    def __init__(self):
        self.passed = 0
        self.failed = 0

    def check(self, name, ok, detail=""):
        if ok:
            self.passed += 1
            print(f"PASS {name}")
        else:
            self.failed += 1
            print(f"FAIL {name} {detail}".rstrip())
        return ok

    def add_target(self, passed, failed):
        self.passed += passed
        self.failed += failed

    def finish(self):
        print(f"TOTAL pass={self.passed} fail={self.failed}")
        sys.exit(0 if self.failed == 0 and self.passed > 0 else 1)


class Board:
    def __init__(self, name, args):
        self.name = name
        if not args.no_flash:
            if not os.path.exists(args.elf):
                sys.exit(f"{args.elf} not found, build with -DUT_ENABLED=ON first")
            print(f"flashing {args.elf}")
            run_cli("-c", "port=SWD", "freq=4000", "-w", args.elf, "0x08000000", "-v", "-rst")
        self.ser = serial.Serial(args.port, args.baud, timeout=1)
        self.reset()

    def reset(self):
        """Reset through ST-Link and wait for the UT_READY banner."""
        self.ser.reset_input_buffer()
        run_cli("-c", "port=SWD", "-rst")
        banner = f"UT_READY {self.name}"
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            line = self.readline(1)
            if line == banner:
                self._settle()
                return
        sys.exit(f"no '{banner}' banner from the board")

    def _settle(self, quiet_s=0.3):
        """ST-Link may reset the MCU twice: drop any repeated banner so binary
        replies of the first command are not mixed with banner text."""
        self.ser.timeout = quiet_s
        while self.ser.read(256):
            pass
        self.ser.reset_input_buffer()

    def readline(self, timeout):
        self.ser.timeout = timeout
        return self.ser.readline().decode(errors="replace").strip()

    def read_exact(self, n, timeout):
        self.ser.timeout = timeout
        return self.ser.read(n)

    def write(self, data):
        self.ser.write(data)

    def run_text(self, cmd, timeout=30):
        """Send a text test command and relay its lines; return (pass, fail)."""
        self.ser.reset_input_buffer()
        self.write(cmd)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = self.readline(1)
            if not line:
                continue
            print(f"  [mcu] {line}")
            if line.startswith("UT_END"):
                fields = dict(f.split("=") for f in line.split()[1:])
                return int(fields["pass"]), int(fields["fail"])
        print("  [mcu] no UT_END before timeout")
        return 0, 1
