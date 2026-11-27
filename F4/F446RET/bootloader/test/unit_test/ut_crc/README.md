# ut_crc: hardware CRC32 vs host CRC32

## Purpose
The bootloader checks every frame with the STM32 CRC unit, the host tool computes
the same CRC in Python. This test proves both give the same value:
poly 0x04C11DB7, init 0xFFFFFFFF, 32-bit little-endian words, no reflection, no final XOR.

## Cases
On target (command `K`), expected values in `test_data.c` (computed with `uart_flash.py`):

| Case | Expected |
|------|----------|
| `test_known_single_words` | 0x12345678 -> 0xDF8A8A2B, 0x00000000 -> 0xC704DD7B, 0xFFFFFFFF -> 0 |
| `test_known_ramp_256` | bytes 0..255 -> 0xB7EC66F4 |
| `test_known_erased_1024` | 1024 x 0xFF -> 0xD000A3E2 |
| `test_header_field_as_bootloader_sees_it` | size header + CRC from the wire validates; one flipped bit fails |
| `test_no_state_between_calls` | each call starts from reset value |
| `test_read_u32_le` | little-endian field decoding |

Host vs MCU (commands `C`, `F`):

| Case | Expected |
|------|----------|
| `host_vs_mcu_*` (5 fixed buffers) | MCU CRC == `uart_flash.crc32_hw()` |
| `host_vs_mcu_50_random_buffers` | 50 random buffers of 4..1024 B all match |
| `with_crc_frame_layout` | `with_crc()` frame = 256 B + CRC LE that the MCU agrees with |
| `rejects_len_not_multiple_of_4` | test command refuses bad length |
| `flash_region_crc_matches_bin` | CRC of the first 4 KB in flash == CRC of `ut_crc.bin` on disk |

## Configure, build and flash
See [unit test overview](../README.md). Option: `-DUT_CRC=ON`.

```bash
python3 test/unit_test/ut_crc/test_host.py
```

## Expected result
`TOTAL pass=15 fail=0`, a few seconds.

## Notes
Needs the CRC peripheral enabled in CubeMX (`MX_CRC_Init` / `HAL_CRC_MspInit`).
