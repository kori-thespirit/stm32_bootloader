/*
 * ut_uart/test_main.c
 *
 * Unit tests for the UART helpers in Core/Src/bootloader.c:
 *   uart_send(), uart_recv() (with overrun clearing), uart_drain()
 * The Python host script (test_host.py) is the peer on the ST-Link VCP.
 *
 * Commands (one byte from the host, then arguments little-endian):
 *   'E' len:u16             uart_recv(len, 2000 ms), reply status:u8 then the
 *                           received bytes, sent back with uart_send()
 *   'S'                     uart_send() bytes 0x00..0xFF
 *   'T' tmo:u16 len:u16     reply 'A', uart_recv(len, tmo),
 *                           reply status:u8 elapsed_ms:u32
 *   'D' idle:u16            reply 'A', uart_drain(idle), reply 'Z' elapsed_ms:u32,
 *                           then uart_recv(1, 1000) and reply status:u8 byte:u8
 *   'O'                     reply 'A', stop reading for 100 ms (host overruns RX),
 *                           reply 'R', uart_recv(1, 1000), reply status:u8 byte:u8
 */
#include "ut_common.h"

/* Unit under test: included so its static functions can be called directly */
#include "bootloader.c"

#define UT_UART_MAX_LEN 512U

static uint8_t s_buf[UT_UART_MAX_LEN];

static uint16_t read_u16_cmd(void)
{
    uint8_t lo = ut_read_byte();
    uint8_t hi = ut_read_byte();
    return (uint16_t)(lo | (hi << 8));
}

static void put_u32(uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        uart_send((uint8_t)(v >> (8 * i)));
    }
}

static void cmd_echo(void)
{
    uint16_t len = read_u16_cmd();
    if (len == 0U || len > UT_UART_MAX_LEN) {
        uart_send(0xEEU);
        return;
    }
    HAL_StatusTypeDef st = uart_recv(s_buf, len, 2000);
    uart_send((uint8_t)st);
    if (st == HAL_OK) {
        for (uint16_t i = 0; i < len; i++) {
            uart_send(s_buf[i]);
        }
    }
}

static void cmd_send_ramp(void)
{
    for (uint32_t i = 0; i < 256U; i++) {
        uart_send((uint8_t)i);
    }
}

static void cmd_timeout(void)
{
    uint16_t tmo = read_u16_cmd();
    uint16_t len = read_u16_cmd();
    if (len == 0U || len > UT_UART_MAX_LEN) {
        uart_send(0xEEU);
        return;
    }
    uart_send('A');
    uint32_t t0 = HAL_GetTick();
    HAL_StatusTypeDef st = uart_recv(s_buf, len, tmo);
    uint32_t elapsed = HAL_GetTick() - t0;
    uart_send((uint8_t)st);
    put_u32(elapsed);
}

static void cmd_drain(void)
{
    uint16_t idle = read_u16_cmd();
    uart_send('A');
    uint32_t t0 = HAL_GetTick();
    uart_drain(idle);
    uint32_t elapsed = HAL_GetTick() - t0;
    uart_send('Z');
    put_u32(elapsed);

    uint8_t byte = 0;
    HAL_StatusTypeDef st = uart_recv(&byte, 1, 1000);
    uart_send((uint8_t)st);
    uart_send(byte);
}

static void cmd_overrun(void)
{
    uart_send('A');
    HAL_Delay(100);            /* host keeps sending: RX overrun */
    uint32_t sr = huart2.Instance->SR;
    uart_send('R');
    uint8_t byte = 0;
    HAL_StatusTypeDef st = uart_recv(&byte, 1, 1000);
    uart_send((uint8_t)st);
    uart_send(byte);
    uart_send((sr & USART_SR_ORE) ? 1U : 0U); /* overrun really happened */
}

int main(void)
{
    ut_board_init();
    s_uart = &huart2; /* bootloader.c keeps its UART handle in a static */
    logger_puts("\r\nUT_READY ut_uart\r\n");

    while (1) {
        switch (ut_read_byte()) {
        case 'E':
            cmd_echo();
            break;
        case 'S':
            cmd_send_ramp();
            break;
        case 'T':
            cmd_timeout();
            break;
        case 'D':
            cmd_drain();
            break;
        case 'O':
            cmd_overrun();
            break;
        default:
            break;
        }
    }
}
