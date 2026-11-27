# ut_bootloader: update session and application check

## Purpose
Check the bootloader logic: the update protocol state machine `receive_image()`
through every success and error path, and the vector table check `app_is_valid()`.

Protocol (see `Core/Tools/README.md`): START -> ACK; size + CRC -> erase -> ACK/NAK;
256 B chunk + CRC -> ACK/NAK (resend, 5 tries); DONE + image CRC -> ACK/NAK.

## Cases
On target (command `V`):

| Case | Expected |
|------|----------|
| `test_app_invalid_when_erased` | erased app area is not valid |
| `test_app_valid_vectors` | SP in RAM (up to 0x20020000), odd PC inside app area -> valid |
| `test_app_invalid_stack_pointer` | SP = 0x20000000, above RAM, or not SRAM -> invalid |
| `test_app_invalid_reset_handler` | even PC, PC in bootloader, PC past flash -> invalid |

Host drives `receive_image()` (command `R`, result = `bl_status_t`):

| Case | Expected |
|------|----------|
| `session_ok` / `session_ok_flash_content` | 1000 B image padded to 1024: all ACK, `BL_OK`, flash CRC == image CRC |
| `header_bad_crc_nak` | NAK, `BL_ERR_CRC`, nothing erased |
| `header_size_zero_nak` / `header_oversize_nak` | NAK, `BL_ERR_SIZE` |
| `header_timeout` | no header for 5 s -> `BL_ERR_TIMEOUT` |
| `header_max_size_ack` | 480 KB accepted (full erase) |
| `chunk_timeout_gives_up_after_retries` | no chunk: 5 NAKs (one per 5 s), `BL_ERR_TIMEOUT` |
| `chunk_bad_crc_nak_then_resend_ack` | flipped bit -> NAK, resend -> ACK |
| `chunk_partial_nak_then_resend_ack` | 100 of 260 B -> NAK after 5 s, resend -> ACK |
| `chunk_errors_session_completes` / `chunk_errors_flash_content` | session still ends `BL_OK`, flash correct |
| `chunk_max_retries` | 5 bad chunks -> 5 NAKs, `BL_ERR_TIMEOUT` |
| `done_wrong_byte_nak` | NAK, `BL_ERR_PROTOCOL` |
| `done_wrong_image_crc_nak` | NAK, `BL_ERR_CRC` |

## Configure, build and flash
See [unit test overview](../README.md). Option: `-DUT_BOOTLOADER=ON`.

```bash
python3 test/unit_test/ut_bootloader/test_host.py
```

## Expected result
`TOTAL pass=19 fail=0`, about 45 s (real 5 s protocol timeouts).

## Notes
`jump_to_app()` and the 2 s boot window in `bootloader_run()` are not unit tested
(the jump never returns). They are covered by the end-to-end update:
flash `build/bootloader.elf`, then `Core/Tools/uart_flash.py app.bin --reset`.
