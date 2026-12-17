# poc_flash

Erases the flash sector at 0x08008000, programs 256 bytes and reads them back.
Compare the first word before, after erase (`0xFFFFFFFF`) and after write (`0x03020100`).
This destroys the application stored there.

## Run

Build: see [PoC overview](../README.md#build), option `-DPOC_FLASH=ON`. Then flash the firmware:

```bash
STM32_Programmer_CLI -c port=SWD freq=4000 -w build/test/poc/poc_flash/poc_flash.elf -v -rst
```

```bash
python3 test/poc/poc_flash/host.py
```
