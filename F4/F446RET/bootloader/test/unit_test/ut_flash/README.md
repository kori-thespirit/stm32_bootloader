# ut_flash: embedded flash helpers

## Purpose
Check the flash functions the bootloader uses on the STM32F446RE
(512 KB, sectors 0-3 16 KB, 4 64 KB, 5-7 128 KB; RM0390 table 4):
`get_sector_from_addr()`, `flash_erase_app()`, `flash_write_chunk()`.

## Cases (on target, command `T`)
| Case | Expected |
|------|----------|
| `test_sector_map_boundaries` | first and last address of every sector maps to the right sector |
| `test_sector_table_matches_hal` | app starts at sector 2 = 0x08008000, 8 sectors, 480 KB app area |
| `test_write_chunk_programs_and_verifies` | 256 B written and read back equal, flash locked again |
| `test_write_chunk_over_programmed_data_fails` | writing over non-erased data (bits 0 -> 1) returns false |
| `test_erase_small_image_keeps_next_sector` | 16 KB image erases sector 2 only, marker in sector 3 survives |
| `test_erase_size_one_byte_over_sector` | 16 KB + 1 B erases sector 3 too |
| `test_erase_full_app_area` | 480 KB erase clears sectors 2-7 including the last chunk of flash |
| `test_write_last_chunk_of_flash` | chunk at 0x0807FF00 programs correctly |
| `test_bootloader_sectors_untouched` | sectors 0-1 (running firmware) still programmed |

## Configure, build and flash
See [unit test overview](../README.md). Option: `-DUT_FLASH=ON`.

```bash
python3 test/unit_test/ut_flash/test_host.py
```

## Expected result
`TOTAL pass=9 fail=0`, about 10 s (two full 480 KB erases).

## Notes
Erases the whole application area.
