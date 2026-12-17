# poc_uart_crc32

Moves data from a Python host to the MCU (USART2 on the ST-Link VCP, 115200 8N1).
Every message carries a CRC32. The MCU answers ACK (`0x79`), or NAK (`0x1F`) to get a chunk again.
The data stays in RAM (64 KB at most).

| Step | Host sends | MCU |
|------|------------|-----|
| 1 | START `0x7F` | ACK |
| 2 | size (u32) + CRC32 | check, ACK |
| 3 | 256-byte chunk + CRC32, repeated | check, ACK, or NAK = send again |
| 4 | DONE `0xD0` + CRC32 of all chunks | compare with the CRC32 of the received data, ACK |

## Run

Build: see [PoC overview](../README.md#build), option `-DPOC_UART_CRC32=ON`. Then flash the firmware:

```bash
STM32_Programmer_CLI -c port=SWD freq=4000 -w build/test/poc/poc_uart_crc32/poc_uart_crc32.elf -v -rst
```

Send 1000 demo bytes, or give a file name:

```bash
python3 test/poc/poc_uart_crc32/host.py
```
