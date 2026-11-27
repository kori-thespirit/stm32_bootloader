# Unit tests: F446 UART bootloader

On-target unit tests for `Core/Src/bootloader.c` and the host tool
`Core/Tools/uart_flash.py`, run on the Nucleo-F446RE.

| Test | Unit under test | Cases | Guide |
|------|-----------------|-------|-------|
| `ut_bootloader` | `receive_image()` update session, `app_is_valid()` | 19 | [ut_bootloader](ut_bootloader/README.md) |
| `ut_uart` | `uart_send()`, `uart_recv()`, `uart_drain()` with the Python peer | 13 | [ut_uart](ut_uart/README.md) |
| `ut_flash` | `get_sector_from_addr()`, `flash_erase_app()`, `flash_write_chunk()` | 9 | [ut_flash](ut_flash/README.md) |
| `ut_crc` | `crc32_hw()` (hardware CRC) vs `crc32_hw()` in `uart_flash.py` | 15 | [ut_crc](ut_crc/README.md) |

## How it works

- Each test is its own firmware image, linked at 0x08000000 in place of the
  bootloader. It does not use `Core/Src/main.c`: board init (HSI 16 MHz,
  USART2 115200 8N1, LD2, CRC) lives in `common/ut_common.c`.
- The unit under test is compiled by including `bootloader.c` in `test_main.c`,
  so its `static` functions are called directly. `Core/` is not modified.
- Each `test_host.py` flashes the image through ST-Link, resets the board, waits
  for `UT_READY <name>` on `/dev/ttyACM0`, then sends one-byte commands. On-target
  cases answer with `PASS`/`FAIL` lines; host cases check the binary replies.
  Every script ends with `TOTAL pass=<n> fail=<n>` and exit code 0 only if all passed.

## Configure, build and run

The root `CMakeLists.txt` only builds tests after applying the patch (same patch in every `ut_*/patch`):

```bash
cd F4/F446RET/bootloader
patch -p1 < test/unit_test/ut_bootloader/patch/root_cmakelists.patch
```

Choose tests by editing the `option(UT_<NAME> ... OFF)` defaults in
`test/unit_test/CMakeLists.txt`, or on the command line (CMake needs a value: `=ON`):

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=./cmake/gcc-arm-none-eabi.cmake -G Ninja \
      -DUT_ENABLED=ON -DUT_BOOTLOADER=ON -DUT_UART=ON -DUT_FLASH=ON -DUT_CRC=ON
cmake --build build
```

```bash
python3 test/unit_test/ut_flash/test_host.py
python3 test/unit_test/ut_crc/test_host.py
python3 test/unit_test/ut_uart/test_host.py
python3 test/unit_test/ut_bootloader/test_host.py
```

Options of every `test_host.py`: `--port` (default `/dev/ttyACM0`), `--elf`
(default `build/test/unit_test/<name>/<name>.elf`), `--no-flash` (board already runs it).
Needs `pyserial` and `STM32_Programmer_CLI` on `PATH`.

To undo the root patch: `patch -p1 -R < test/unit_test/ut_bootloader/patch/root_cmakelists.patch`

## Notes

- The tests overwrite the bootloader (sectors 0-1) and erase the app area. Afterwards
  flash `build/bootloader.elf` again and send the app with `Core/Tools/uart_flash.py`.
- `ut_bootloader` takes about 45 s: it waits for the real 5 s protocol timeouts.
