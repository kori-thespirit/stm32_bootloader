
#include "main.h"
#include "uart_interrupt_example.h"
#include <assert.h>
#include <stdint.h>
#include <string.h>

static void interrupt_echo();

static uint8_t int_rx_buf[10] = {0};
static uint8_t int_tx_buf[10] = {0};
UART_HandleTypeDef *g_p_uart = NULL;
bool interrupt_trigger = false;
static void polling_print(char *str)
{
    char temp[100] = {0};
    strncpy(temp, str, sizeof(temp) - 3);
    strncat(temp, "\r\n", sizeof(temp) - strlen(temp) - 1);
    HAL_UART_Transmit(g_p_uart, (uint8_t*)temp, strlen(temp), 3000);

}
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    static uint8_t rx_count = 0;
    interrupt_trigger = true;
    uint8_t ch = int_rx_buf[rx_count];
    rx_count++;

    /* Flush on newline or when the buffer is full */
    if (ch == '\n' || rx_count == sizeof(int_rx_buf)) {
        memcpy(int_tx_buf, int_rx_buf, rx_count);
        (void)HAL_UART_Transmit_IT(huart, int_tx_buf, rx_count);
        rx_count = 0;
    }
    (void)HAL_UART_Receive_IT(g_p_uart, int_rx_buf + rx_count, 1);
}

void uart_interrupt_echo(UART_HandleTypeDef *puart)
{
    HAL_StatusTypeDef ret = HAL_OK;
    g_p_uart = puart;
    polling_print("Starting interrupt echo example");
    ret = HAL_UART_Receive_IT(g_p_uart, int_rx_buf, 1);
    assert(HAL_OK == ret);
    polling_print("Waiting for input...");
}
bool uart_get_interrupt() { return interrupt_trigger; }
void uart_clear_interrupt() { interrupt_trigger = false; }
