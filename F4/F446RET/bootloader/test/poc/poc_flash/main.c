/*
 * PoC: erase and program the embedded flash, then read it back.
 *
 * Flash rules shown here:
 *   - erase works on whole sectors and sets every bit to 1 (0xFF bytes)
 *   - programming can only change bits from 1 to 0, so erase first
 *   - flash is locked: unlock, do the work, lock again
 */
#include "ut_common.h" /* ut_board_init(), ut_read_byte(), logger */
#include <string.h>

#define BL_APP_ADDRESS 0x08008000U /* sectors 0-1 hold this program, do not touch them */
#define BL_CHUNK_SIZE  256U

/* Start address of flash sectors 0..7 (RM0390, Table 4) */
static const uint32_t s_sector_start[] = {
    0x08000000U, // Sector 0, 16Kb
    0x08004000U, // Sector 1, 16Kb
    0x08008000U, // Sector 2, 16Kb
    0x0800C000U, // Sector 3, 16Kb
    0x08010000U, // Sector 4, 64Kb
    0x08020000U, // Sector 5, 128Kb
    0x08040000U, // Sector 6, 128Kb
    0x08060000U, // Sector 7, 128Kb
};
#define BL_SECTOR_COUNT     (sizeof(s_sector_start) / sizeof(s_sector_start[0]))
#define BL_APP_FIRST_SECTOR FLASH_SECTOR_2

static const char *TAG = "poc_flash";

/* To check which sector that the specified address belong */
static uint32_t get_sector_from_addr(uint32_t addr)
{
    uint32_t sector = 0;
    for (uint32_t i = 0; i < BL_SECTOR_COUNT; i++) {
        if (addr >= s_sector_start[i]) {
            sector = i;
        }
    }
    return sector;
}

/* Erase every sector that size bytes from BL_APP_ADDRESS touch */
static bool flash_erase_app(uint32_t size)
{
    FLASH_EraseInitTypeDef erase = {0};
    uint32_t sector_error = 0;
    uint32_t last_sector = get_sector_from_addr(BL_APP_ADDRESS + size - 1U);

    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = BL_APP_FIRST_SECTOR;
    erase.NbSectors = last_sector - BL_APP_FIRST_SECTOR + 1U;
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; /* 2.7-3.6 V, x32 parallelism */

    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_OPERR | FLASH_FLAG_WRPERR |
                           FLASH_FLAG_PGAERR | FLASH_FLAG_PGPERR | FLASH_FLAG_PGSERR);
    HAL_StatusTypeDef ret = HAL_FLASHEx_Erase(&erase, &sector_error);
    HAL_FLASH_Lock();

    return (ret == HAL_OK) && (sector_error == 0xFFFFFFFFU);
}

static bool flash_write_chunk(uint32_t addr, const uint8_t *data, uint32_t len)
{
    bool ok = true;

    HAL_FLASH_Unlock();
    for (uint32_t i = 0; i < len; i += 4U) {
        uint32_t word;
        memcpy(&word, &data[i], sizeof(word));
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + i, word) != HAL_OK) {
            ok = false;
            break;
        }
    }
    HAL_FLASH_Lock();

    /* Read back: catches flash programming faults */
    return ok && (memcmp((const void *)addr, data, len) == 0);
}

static void log_first_word(const char *when)
{
    /* Flash is memory mapped: reading it is a plain pointer access */
    LGI("%s: 0x%08lX", when, *(volatile uint32_t *)BL_APP_ADDRESS);
}

int main(void)
{
    static uint8_t chunk[BL_CHUNK_SIZE];

    ut_board_init();
    for (uint32_t i = 0; i < BL_CHUNK_SIZE; i++) {
        chunk[i] = (uint8_t)i;
    }
    LGI("send any byte to start");

    while (1) {
        (void)ut_read_byte();
        LGI("address 0x%08lX is in sector %lu", (uint32_t)BL_APP_ADDRESS,
            get_sector_from_addr(BL_APP_ADDRESS));
        log_first_word("before");

        LGI("erase: %s", flash_erase_app(BL_CHUNK_SIZE) ? "ok" : "error");
        log_first_word("after erase");

        LGI("write: %s", flash_write_chunk(BL_APP_ADDRESS, chunk, BL_CHUNK_SIZE) ? "ok" : "error");
        log_first_word("after write");
        LGI("done");
    }
}
