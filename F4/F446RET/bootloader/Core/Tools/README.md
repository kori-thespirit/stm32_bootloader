# UART bootloader host tool

`uart_flash.py` sends an application image to the STM32F446RE UART bootloader
over the Nucleo ST-Link virtual COM port (USART2, 115200 8N1).

## Flash layout

| Region      | Address                   | Size   |
|-------------|---------------------------|--------|
| Bootloader  | 0x08000000 - 0x08007FFF   | 32 KB  |
| Application | 0x08008000 - 0x0807FFFF   | 480 KB |

The application must be linked at 0x08008000 and set `SCB->VTOR` to that
address (see `F4/F446RET/Use_UART_STlinkv21`).

## Usage

```bash
arm-none-eabi-objcopy -O binary F4/F446RET/Use_UART_STlinkv21/build/Use_UART_STlinkv21.elf app.bin
python3 F4/F446RET/bootloader/Core/Tools/uart_flash.py app.bin --reset
```

Options: `--port` (default `/dev/ttyACM0`), `--baud` (default 115200),
`--reset` (reset the board through ST-Link; without it, press RESET when asked).
Needs `pyserial`.

After reset the bootloader waits 2 s for a host (LD2 blinks fast), then starts
the application. With no valid application, or after a failed update, it stays
in the bootloader until an update succeeds.

## Protocol

Every step gets a one-byte reply: ACK `0x79` or NAK `0x1F`.
Multi-byte fields are little-endian.

| Step   | Host sends                          | Bootloader                                                  |
|--------|-------------------------------------|-------------------------------------------------------------|
| Start  | `0x7F` (repeated every 100 ms)      | ACK                                                         |
| Header | size (u32) + CRC32(size)            | checks CRC and size, erases the sectors needed, ACK / NAK   |
| Chunk  | 256 data bytes + CRC32(chunk)       | checks CRC, writes, reads back, ACK; NAK = send it again    |
| Done   | `0xD0` + CRC32(whole padded image)  | CRC over app flash; ACK and jump, NAK and stay in bootloader |

- The image is padded with `0xFF` up to a multiple of 256 bytes.
- A chunk is resent up to 5 times after a NAK. If the host gets no reply at
  all, it stops, because it cannot tell whether the chunk was written.

## CRC32 format

The bootloader uses the STM32 hardware CRC unit, and the host computes the same value:

- polynomial `0x04C11DB7`, initial value `0xFFFFFFFF`
- no input/output reflection, no final XOR
- data fed as 32-bit little-endian words (lengths are multiples of 4)

This equals CRC-32/MPEG-2 computed over each 4-byte word with its bytes reversed.
