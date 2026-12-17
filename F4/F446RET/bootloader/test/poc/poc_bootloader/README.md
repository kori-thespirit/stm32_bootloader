# poc_bootloader

Starts the application stored at 0x08008000: blink LD2 for 2 s, check the first two words
of the application, then jump to it. The application is written by `host.py` directly through ST-Link.

## Run

Build: see [PoC overview](../README.md#build), option `-DPOC_BOOTLOADER=ON`. Then flash the firmware:

```bash
STM32_Programmer_CLI -c port=SWD freq=4000 -w build/test/poc/poc_bootloader/poc_bootloader.elf -v -rst
```

Write the application (linked at 0x08008000, for example `Use_UART_STlinkv21`) and reset the board.
Make the `.bin` with `arm-none-eabi-objcopy -O binary app.elf app.bin`.

```bash
python3 test/poc/poc_bootloader/host.py app.bin
```

Serial output, then the output of the application:

```
I|poc_bootloader|bootloader started
I|poc_bootloader|jump to 0x08008000
```
