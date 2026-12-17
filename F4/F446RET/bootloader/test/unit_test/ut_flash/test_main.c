/*
 * ut_flash/test_main.c
 *
 * On-target unit tests for the embedded flash helpers in Core/Src/bootloader.c:
 *   get_sector_from_addr(), flash_erase_app(), flash_write_chunk()
 *
 * The test firmware runs from sectors 0-1 (like the bootloader) and only erases
 * and programs the application area (sectors 2-7). Any application there is lost.
 *
 * Commands (one byte from the host):
 *   'T'  run all tests, print PASS/FAIL lines and UT_END
 */
#include "ut_common.h"

/* Unit under test: included so its static functions can be called directly */
#include "bootloader.c"

#define WORD(addr)  (*(volatile const uint32_t *)(addr))

static uint8_t s_pattern[BL_CHUNK_SIZE] __attribute__((aligned(4)));

static void fill_pattern(uint8_t seed)
{
    for (uint32_t i = 0; i < sizeof(s_pattern); i++) {
        s_pattern[i] = (uint8_t)(seed + i * 7U);
    }
}

static bool region_is_erased(uint32_t addr, uint32_t len)
{
    for (uint32_t i = 0; i < len; i += 4U) {
        if (WORD(addr + i) != 0xFFFFFFFFU) {
            return false;
        }
    }
    return true;
}

static bool flash_is_locked(void)
{
    return (FLASH->CR & FLASH_CR_LOCK) != 0U;
}

/* ------------------------------------------------------------ Cases --- */

static void test_sector_map_boundaries(void)
{
    UT_CHECK(get_sector_from_addr(0x08000000U) == 0U);
    UT_CHECK(get_sector_from_addr(0x08003FFFU) == 0U);
    UT_CHECK(get_sector_from_addr(0x08004000U) == 1U);
    UT_CHECK(get_sector_from_addr(0x08007FFFU) == 1U);
    UT_CHECK(get_sector_from_addr(0x08008000U) == 2U);
    UT_CHECK(get_sector_from_addr(0x0800BFFFU) == 2U);
    UT_CHECK(get_sector_from_addr(0x0800C000U) == 3U);
    UT_CHECK(get_sector_from_addr(0x08010000U) == 4U);
    UT_CHECK(get_sector_from_addr(0x0801FFFFU) == 4U);
    UT_CHECK(get_sector_from_addr(0x08020000U) == 5U);
    UT_CHECK(get_sector_from_addr(0x08040000U) == 6U);
    UT_CHECK(get_sector_from_addr(0x08060000U) == 7U);
    UT_CHECK(get_sector_from_addr(0x0807FFFFU) == 7U);
}

static void test_sector_table_matches_hal(void)
{
    /* App must start exactly at a sector boundary, and that sector is FLASH_SECTOR_2 */
    UT_CHECK(s_sector_start[BL_APP_FIRST_SECTOR] == BL_APP_ADDRESS);
    UT_CHECK(BL_SECTOR_COUNT == 8U);
    UT_CHECK(BL_APP_END == FLASH_BASE + 512U * 1024U);
    UT_CHECK(BL_APP_MAX_SIZE == 480U * 1024U);
}

static void test_write_chunk_programs_and_verifies(void)
{
    UT_CHECK(flash_erase_app(BL_CHUNK_SIZE));
    UT_CHECK(region_is_erased(BL_APP_ADDRESS, BL_CHUNK_SIZE));

    fill_pattern(0x11);
    UT_CHECK(flash_write_chunk(BL_APP_ADDRESS, s_pattern, BL_CHUNK_SIZE));
    UT_CHECK(memcmp((const void *)BL_APP_ADDRESS, s_pattern, BL_CHUNK_SIZE) == 0);
    UT_CHECK(flash_is_locked());
}

static void test_write_chunk_over_programmed_data_fails(void)
{
    /* Flash bits only go 1 -> 0 without an erase: writing the inverted
     * pattern over the previous one must be reported as a failure */
    fill_pattern(0x11);
    for (uint32_t i = 0; i < sizeof(s_pattern); i++) {
        s_pattern[i] = (uint8_t)~s_pattern[i];
    }
    UT_CHECK(!flash_write_chunk(BL_APP_ADDRESS, s_pattern, BL_CHUNK_SIZE));
    UT_CHECK(flash_is_locked());

    /* Leave the flash controller usable for the next test */
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
    HAL_FLASH_Lock();
}

static void test_erase_small_image_keeps_next_sector(void)
{
    /* Program a marker at the start of sector 3, then erase for an image that
     * fits in sector 2 only: sector 3 must keep its marker */
    UT_CHECK(flash_erase_app(2U * 16U * 1024U)); /* sectors 2-3 */
    fill_pattern(0x22);
    UT_CHECK(flash_write_chunk(0x08008000U, s_pattern, BL_CHUNK_SIZE));
    UT_CHECK(flash_write_chunk(0x0800C000U, s_pattern, BL_CHUNK_SIZE));

    UT_CHECK(flash_erase_app(16U * 1024U)); /* exactly sector 2 */
    UT_CHECK(region_is_erased(0x08008000U, BL_CHUNK_SIZE));
    UT_CHECK(WORD(0x0800BFFCU) == 0xFFFFFFFFU);
    UT_CHECK(memcmp((const void *)0x0800C000U, s_pattern, BL_CHUNK_SIZE) == 0);
}

static void test_erase_size_one_byte_over_sector(void)
{
    /* 16 KB + 1 byte must spill into sector 3 */
    UT_CHECK(flash_erase_app(16U * 1024U + 1U));
    UT_CHECK(region_is_erased(0x0800C000U, BL_CHUNK_SIZE));
}

static void test_erase_full_app_area(void)
{
    /* Put a marker at the start of every app sector and in the last chunk of
     * flash, then erase the whole 480 KB: every marker must be gone */
    UT_CHECK(flash_erase_app(BL_APP_MAX_SIZE));
    fill_pattern(0x33);
    for (uint32_t s = BL_APP_FIRST_SECTOR; s < BL_SECTOR_COUNT; s++) {
        UT_CHECK(flash_write_chunk(s_sector_start[s], s_pattern, BL_CHUNK_SIZE));
    }
    UT_CHECK(flash_write_chunk(BL_APP_END - BL_CHUNK_SIZE, s_pattern, BL_CHUNK_SIZE));

    UT_CHECK(flash_erase_app(BL_APP_MAX_SIZE));
    for (uint32_t s = BL_APP_FIRST_SECTOR; s < BL_SECTOR_COUNT; s++) {
        UT_CHECK(region_is_erased(s_sector_start[s], BL_CHUNK_SIZE));
    }
    UT_CHECK(region_is_erased(BL_APP_END - BL_CHUNK_SIZE, BL_CHUNK_SIZE));
    UT_CHECK(flash_is_locked());
}

static void test_write_last_chunk_of_flash(void)
{
    fill_pattern(0x44);
    UT_CHECK(flash_write_chunk(BL_APP_END - BL_CHUNK_SIZE, s_pattern, BL_CHUNK_SIZE));
    UT_CHECK(memcmp((const void *)(BL_APP_END - BL_CHUNK_SIZE), s_pattern, BL_CHUNK_SIZE) == 0);
}

static void test_bootloader_sectors_untouched(void)
{
    /* This firmware runs from sectors 0-1: if any test had erased them we would
     * not be here, but also check the vector table is still programmed */
    UT_CHECK(WORD(FLASH_BASE) != 0xFFFFFFFFU);
    UT_CHECK(WORD(FLASH_BASE + 4U) != 0xFFFFFFFFU);
}

static void run_all(void)
{
    ut_begin();
    UT_RUN(test_sector_map_boundaries);
    UT_RUN(test_sector_table_matches_hal);
    UT_RUN(test_write_chunk_programs_and_verifies);
    UT_RUN(test_write_chunk_over_programmed_data_fails);
    UT_RUN(test_erase_small_image_keeps_next_sector);
    UT_RUN(test_erase_size_one_byte_over_sector);
    UT_RUN(test_erase_full_app_area);
    UT_RUN(test_write_last_chunk_of_flash);
    UT_RUN(test_bootloader_sectors_untouched);
    ut_end();
}

int main(void)
{
    ut_board_init();
    logger_puts("\r\nUT_READY ut_flash\r\n");

    while (1) {
        if (ut_read_byte() == 'T') {
            run_all();
        }
    }
}
