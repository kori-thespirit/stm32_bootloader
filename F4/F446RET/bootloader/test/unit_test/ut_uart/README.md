# ut_uart: UART link between MCU and Python

## Purpose
Check the UART helpers of the bootloader against a real host on the ST-Link VCP
(USART2, 115200 8N1): `uart_send()`, `uart_recv()` (timeout, overrun clearing),
`uart_drain()`.

## Cases (host drives, MCU answers)
| Case | Expected |
|------|----------|
| `echo_{1,4,8,260,512}_bytes` | `uart_recv` gets the bytes, `uart_send` returns them unchanged (260 = chunk frame) |
| `send_ramp_256` | 256 bytes in order, none lost |
| `recv_partial_times_out` | 2 of 4 bytes -> `HAL_TIMEOUT` after 200 ms (190-260 ms) |
| `recv_nothing_times_out` | no bytes -> `HAL_TIMEOUT` after 200 ms |
| `recv_complete_before_timeout` | 4 of 4 bytes -> `HAL_OK` in < 200 ms |
| `drain_discards_burst` | 200 junk bytes dropped, next byte read is the fresh 0x5A |
| `drain_waits_for_quiet_line` | drain lasts at least the 50 ms idle time |
| `overrun_happened` | MCU stops reading for 100 ms while host sends: ORE set |
| `recv_recovers_after_overrun` | next `uart_recv` returns `HAL_OK` and the fresh byte, not stale data |

## Configure, build and flash
See [unit test overview](../README.md). Option: `-DUT_UART=ON`.

```bash
python3 test/unit_test/ut_uart/test_host.py
```

## Expected result
`TOTAL pass=13 fail=0`, a few seconds.

## Notes
Timing limits allow for USB latency of the ST-Link VCP.
