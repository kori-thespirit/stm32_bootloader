#!/usr/bin/env python3
"""ut_flash host runner: flash the test firmware, run the on-target flash tests."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import ut_host  # noqa: E402

NAME = "ut_flash"


def main():
    args = ut_host.parse_args(NAME, __doc__)
    board = ut_host.Board(NAME, args)
    results = ut_host.Results()
    # Full 480 KB erase runs twice: allow plenty of time
    results.add_target(*board.run_text(b"T", timeout=60))
    results.finish()


if __name__ == "__main__":
    main()
