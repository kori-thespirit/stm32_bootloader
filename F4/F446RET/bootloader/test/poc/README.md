# PoC: building blocks of the F446 UART bootloader

Small, separate programs for new project members. Each shows one building block;
read and run them in this order before reading the bootloader in `Core/Src/bootloader.c`.

| PoC | Shows |
|-----|-------|
| [poc_uart_crc32](poc_uart_crc32/README.md) | Move data from a Python host to the MCU, checked by CRC32 |
| [poc_flash](poc_flash/README.md) | Erase, program and read back the embedded flash |
| [poc_bootloader](poc_bootloader/README.md) | Start an application stored at 0x08008000 |

These are not tests: to check the bootloader source code see [unit_test](../unit_test/README.md).
Board init and logger come from `../unit_test/common`.

## Build

Run from `F4/F446RET/bootloader`. The patch adds `test/poc` to the root `CMakeLists.txt`:

```bash
patch -p1 < test/poc/patch/root_cmakelists.patch
```

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=./cmake/gcc-arm-none-eabi.cmake -G Ninja \
      -DPOC_ENABLED=ON -DPOC_UART_CRC32=ON -DPOC_FLASH=ON -DPOC_BOOTLOADER=ON
cmake --build build
```

To undo the patch: `patch -p1 -R < test/poc/patch/root_cmakelists.patch`

The Python scripts need `pyserial`, and `STM32_Programmer_CLI` on `PATH`.
Every PoC replaces the bootloader on the board: flash `build/bootloader.elf` again afterwards.
