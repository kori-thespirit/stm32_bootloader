/*
 * ut_common.c
 *
 * Board init and result printing shared by all unit tests.
 */
#include "ut_common.h"

UART_HandleTypeDef huart2;
CRC_HandleTypeDef hcrc;

static uint32_t s_pass;
static uint32_t s_fail;
static bool s_case_failed;
static const char *s_case_name;

/* ------------------------------------------------------------ Board --- */

static void ut_clock_init(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        Error_Handler();
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0) != HAL_OK) {
        Error_Handler();
    }
}

void ut_board_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    HAL_Init();
    ut_clock_init();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_WritePin(USR_LED_GPIO_Port, USR_LED_Pin, GPIO_PIN_RESET);
    gpio.Pin = USR_LED_Pin;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(USR_LED_GPIO_Port, &gpio);

    huart2.Instance = USART2;
    huart2.Init.BaudRate = 115200;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }
    logger_start(ut_write);

    hcrc.Instance = CRC;
    if (HAL_CRC_Init(&hcrc) != HAL_OK) {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {
    }
}

/* ------------------------------------------------------------- UART --- */

void ut_write(const void *buf, uint16_t len)
{
    (void)HAL_UART_Transmit(&huart2, (uint8_t *)buf, len, 1000);
}

/* 
 * Convert a 32-bit unsigned integer to a hexadecimal string and print it.
 * Example: 
 * Input: value is 3000
 * Output: "0x00000BB8"
 */
void ut_print_u32(uint32_t value)
{
#define MAX_LEN_HEX_DIGITS 8 // sizeof(uint32_t), 0xFFFF FFFF has 8 hex digits
#define NIBBLE_BITS 4
    static const char hex[] = "0123456789ABCDEF";
    char buf[11] = "0x";
    /* Fetching each nibble (4 bits) of the 32-bit value and converting it to its hexadecimal representation.
    Example
    Input value: 305419896
    Output string: 0x12345678
    buf[0] = '0'
    buf[1] = 'x'
    buf[2 + 0] = hex[(value >> 28) & 0xF] // highest nibble, from bit 28 to 31, i.e., '1'
    buf[2 + 1] = hex[(value >> 24) & 0xF] // next nibble, from bit 24 to 27, i.e., '2'
    ...
    buf[2 + 7] = hex[(value >> 0) & 0xF] // lowest nibble, from bit 0 to 3, i.e., '8' */
    for (int i = 0; i < MAX_LEN_HEX_DIGITS; i++) {
        buf[2 + i] = hex[(value >> (28 - NIBBLE_BITS * i)) & 0xFU];
    }
    // Null-terminate the string to ensure it is a valid C string.
    buf[10] = '\0';
    logger_puts(buf);
#undef MAX_LEN_HEX_DIGITS
}

void ut_print_dec(uint32_t value)
{
    char buf[11];
    int i = sizeof(buf) - 1;
    buf[i] = '\0';
    do {
        buf[--i] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U && i > 0);
    logger_puts(&buf[i]);
}

uint8_t ut_read_byte(void)
{
    uint8_t byte = 0;
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    while (HAL_UART_Receive(&huart2, &byte, 1, HAL_MAX_DELAY) != HAL_OK) {
        __HAL_UART_CLEAR_OREFLAG(&huart2);
    }
    return byte;
}

void ut_put_u32_le(uint32_t value)
{
    uint8_t buf[4] = {
        (uint8_t)value,         // Lowest address get LSB byte, i.e 0x78 from 0x12345678
        (uint8_t)(value >> 8),  // 0x56
        (uint8_t)(value >> 16), // 0x34
        (uint8_t)(value >> 24), // Highest address get MSB byte, i.e 0x12
    };
    ut_write(buf, sizeof(buf));
}

/* ------------------------------------------------------------ Cases --- */

void ut_begin(void)
{
    s_pass = 0;
    s_fail = 0;
}

void ut_case_start(const char *name)
{
    s_case_name = name;
    s_case_failed = false;
}

void ut_case_fail(int line, const char *expr)
{
    s_case_failed = true;
    logger_puts("FAIL ");
    logger_puts(s_case_name);
    logger_puts(" line ");
    ut_print_dec((uint32_t)line);
    logger_puts(": ");
    logger_puts(expr);
    logger_puts("\r\n");
}

void ut_case_end(void)
{
    if (s_case_failed) {
        s_fail++;
    } else {
        s_pass++;
        logger_puts("PASS ");
        logger_puts(s_case_name);
        logger_puts("\r\n");
    }
}

void ut_end(void)
{
    logger_puts("UT_END pass=");
    ut_print_dec(s_pass);
    logger_puts(" fail=");
    ut_print_dec(s_fail);
    logger_puts("\r\n");
}
