/*
 * bootloader.c
 *
 * Simple UART bootloader for STM32F446RE. See bootloader.h for the protocol.
 */
#include "bootloader.h"
#include "main.h"
#include <stdbool.h>
#include <string.h>

typedef enum {
    BL_OK = 0,
    BL_ERR_TIMEOUT,
    BL_ERR_SIZE,
    BL_ERR_FLASH,
    BL_ERR_PROTOCOL,
    BL_ERR_CRC,
} bl_status_t;

/* Start address of flash sectors 0..7 on STM32F446xE (512 KB, single bank) 
 * See RM0390, section 3.3 "Embedded flash memory", Table 4, page 67
 * Link: https://www.st.com/resource/en/reference_manual/dm00135183.pdf
 * */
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
#define BL_APP_FIRST_SECTOR FLASH_SECTOR_2 // Application flash sector

static UART_HandleTypeDef *s_uart;
static CRC_HandleTypeDef *s_crc;
/* One frame = chunk data followed by its CRC32 */
static uint8_t s_chunk[BL_CHUNK_SIZE + BL_CRC_SIZE] __attribute__((aligned(4)));

/* ----------------------------------------------------------------- CRC --- */

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
        ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) |
        ((uint32_t)p[3] << 24);
}

/* Hardware CRC32 over len bytes (len multiple of 4, buf 4-byte aligned).
 * HAL_CRC_Calculate resets the unit to 0xFFFFFFFF first. */
static uint32_t crc32_hw(const void *buf, uint32_t len)
{
    return HAL_CRC_Calculate(s_crc, (uint32_t *)buf, len / 4U);
}

/* ---------------------------------------------------------------- UART --- */

static void uart_send(uint8_t byte)
{
    (void)HAL_UART_Transmit(s_uart, &byte, 1, 100);
}

static HAL_StatusTypeDef uart_recv(uint8_t *buf, uint16_t len, uint32_t timeout_ms)
{
    __HAL_UART_CLEAR_OREFLAG(s_uart);
    return HAL_UART_Receive(s_uart, buf, len, timeout_ms);
}

/* Remove the corrupted data until the UART port has not been received data for idle_ms */
static void uart_drain(uint32_t idle_ms)
{
    uint8_t dummy;
    while (uart_recv(&dummy, 1, idle_ms) == HAL_OK) {
    }
}

/* --------------------------------------------------------------- Flash --- */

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

/* ------------------------------------------------------------- Session --- */

static bl_status_t receive_image(void)
{
    uint8_t header[4 + BL_CRC_SIZE] __attribute__((aligned(4)));
    if (uart_recv(header, sizeof(header), BL_CMD_TIMEOUT_MS) != HAL_OK) {
        return BL_ERR_TIMEOUT;
    }
    if (crc32_hw(header, 4U) != read_u32_le(&header[4])) {
        uart_send(BL_NAK);
        return BL_ERR_CRC;
    }
    uint32_t size = read_u32_le(header);

    if (size == 0U || size > BL_APP_MAX_SIZE) {
        uart_send(BL_NAK);
        return BL_ERR_SIZE;
    }

    HAL_GPIO_WritePin(USR_LED_GPIO_Port, USR_LED_Pin, GPIO_PIN_SET);
    if (!flash_erase_app(size)) {
        uart_send(BL_NAK);
        return BL_ERR_FLASH;
    }
    uart_send(BL_ACK);

    uint32_t chunks = (size + BL_CHUNK_SIZE - 1U) / BL_CHUNK_SIZE;
    uint32_t addr = BL_APP_ADDRESS;
    for (uint32_t n = 0; n < chunks; n++) {
        uint32_t retry = 0;
        for (;;) {
            if (uart_recv(s_chunk, sizeof(s_chunk), BL_CMD_TIMEOUT_MS) == HAL_OK) {
                /* Write only a chunk that arrived intact */
                if (crc32_hw(s_chunk, BL_CHUNK_SIZE) == read_u32_le(&s_chunk[BL_CHUNK_SIZE]) &&
                    flash_write_chunk(addr, s_chunk, BL_CHUNK_SIZE)) {
                    uart_send(BL_ACK);
                    break;
                }
            } else {
                uart_drain(50); /* drop a partial chunk before asking again */
            }
            uart_send(BL_NAK);
            if (++retry >= BL_MAX_RETRY) {
                return BL_ERR_TIMEOUT;
            }
        }
        addr += BL_CHUNK_SIZE;
        HAL_GPIO_TogglePin(USR_LED_GPIO_Port, USR_LED_Pin);
    }

    uint8_t done[1 + BL_CRC_SIZE];
    if (uart_recv(done, sizeof(done), BL_CMD_TIMEOUT_MS) != HAL_OK || done[0] != BL_DONE) {
        uart_send(BL_NAK);
        return BL_ERR_PROTOCOL;
    }
    /* End-to-end check: CRC of what is really in flash vs CRC of the host image */
    if (crc32_hw((const void *)BL_APP_ADDRESS, chunks * BL_CHUNK_SIZE) != read_u32_le(&done[1])) {
        uart_send(BL_NAK);
        return BL_ERR_CRC;
    }
    uart_send(BL_ACK);
    return BL_OK;
}

/* ---------------------------------------------------------------- Jump --- */

static bool app_is_valid(void)
{
    uint32_t sp = *(volatile uint32_t *)BL_APP_ADDRESS;
    uint32_t pc = *(volatile uint32_t *)(BL_APP_ADDRESS + 4U);

    bool sp_ok = (sp > SRAM1_BASE) && (sp <= SRAM1_BASE + 128U * 1024U);
    bool pc_ok = (pc & 1U) && (pc > BL_APP_ADDRESS) && (pc < BL_APP_END);
    return sp_ok && pc_ok;
}

static void jump_to_app(void)
{
    uint32_t app_sp = *(volatile uint32_t *)BL_APP_ADDRESS;
    uint32_t app_pc = *(volatile uint32_t *)(BL_APP_ADDRESS + 4U);

    /* Put the chip back close to reset state so the app's HAL_Init starts clean */
    HAL_UART_DeInit(s_uart);
    HAL_CRC_DeInit(s_crc);
    HAL_GPIO_DeInit(USR_LED_GPIO_Port, USR_LED_Pin);
    HAL_RCC_DeInit();
    HAL_DeInit();

    __disable_irq();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;
    for (uint32_t i = 0; i < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }
    SCB->VTOR = BL_APP_ADDRESS;
    __DSB();
    __ISB();
    /* CubeMX apps never call __enable_irq(), so leave PRIMASK cleared for them */
    __enable_irq();

    __set_MSP(app_sp);
    ((void (*)(void))app_pc)();

    while (1) {
    }
}

/* -------------------------------------------------------------- Public --- */

void bootloader_run(UART_HandleTypeDef *huart, CRC_HandleTypeDef *hcrc)
{
    s_uart = huart;
    s_crc = hcrc;
    bool stay = !app_is_valid();
    uint32_t start = HAL_GetTick();

    uart_drain(10);
    for (;;) {
        uint8_t byte = 0;
        if (uart_recv(&byte, 1, 100) == HAL_OK && byte == BL_START) {
            uart_drain(10); /* host may have repeated BL_START */
            uart_send(BL_ACK);
            if (receive_image() == BL_OK && app_is_valid()) {
                jump_to_app();
            }
            /* Failed update: the app area is erased or partial, stay here */
            uart_drain(50);
            stay = true;
        }

        HAL_GPIO_TogglePin(USR_LED_GPIO_Port, USR_LED_Pin); /* fast blink = bootloader */

        if (!stay && (HAL_GetTick() - start) >= BL_BOOT_WAIT_MS) {
            jump_to_app();
        }
    }
}
