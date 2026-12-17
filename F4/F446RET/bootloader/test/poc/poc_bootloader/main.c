/*
 * PoC: start the application stored at 0x08008000.
 *
 * The bootloader (this program) is at 0x08000000, the application at 0x08008000.
 * host.py writes the application there through ST-Link, so there is no UART
 * transfer here: that is shown in poc_uart_crc32 and poc_flash.
 *
 * An application starts with its vector table:
 *   word 0: initial stack pointer
 *   word 1: address of its reset handler (bit 0 set: Thumb code)
 */
#include "ut_common.h" /* ut_board_init(), huart2, hcrc, logger */

#define BL_APP_ADDRESS  0x08008000U
#define BL_APP_END      0x08080000U /* end of 512 KB flash */
#define BL_BOOT_WAIT_MS 2000U

static const char *TAG = "poc_bootloader";

/* Erased flash reads 0xFFFFFFFF, which is neither a stack nor a code address */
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
    HAL_UART_DeInit(&huart2);
    HAL_CRC_DeInit(&hcrc);
    HAL_GPIO_DeInit(USR_LED_GPIO_Port, USR_LED_Pin);
    HAL_RCC_DeInit();
    HAL_DeInit();

    /* No interrupt of the bootloader may fire inside the application */
    __disable_irq();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;
    for (uint32_t i = 0; i < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); i++) {
        NVIC->ICER[i] = 0xFFFFFFFFU;
        NVIC->ICPR[i] = 0xFFFFFFFFU;
    }

    /* Interrupts now use the vector table of the application */
    SCB->VTOR = BL_APP_ADDRESS;
    __DSB();
    __ISB();
    /* CubeMX apps never call __enable_irq(), so leave PRIMASK cleared for them */
    __enable_irq();

    /* Same as what the CPU does at reset: load the stack pointer, go to reset handler */
    __set_MSP(app_sp);
    ((void (*)(void))app_pc)();

    while (1) {
    }
}

int main(void)
{
    ut_board_init();
    LGI("bootloader started");

    /* Fast blink = bootloader */
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < BL_BOOT_WAIT_MS) {
        HAL_GPIO_TogglePin(USR_LED_GPIO_Port, USR_LED_Pin);
        HAL_Delay(100);
    }

    if (app_is_valid()) {
        LGI("jump to 0x%08lX", (uint32_t)BL_APP_ADDRESS);
        jump_to_app();
    }

    LGI("no application at 0x%08lX", (uint32_t)BL_APP_ADDRESS);
    while (1) {
    }
}
