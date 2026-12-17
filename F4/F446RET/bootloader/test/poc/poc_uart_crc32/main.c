/*
 * PoC: transfer data from a Python host to the MCU over UART, checked by CRC32.
 *
 * Flow (host.py is the other side):
 *   1. host: START                            MCU: ACK
 *   2. host: size + CRC32(size)               MCU: ACK
 *   3. host: 256-byte chunk + CRC32(chunk)    MCU: ACK, or NAK = send it again
 *   4. host: DONE + CRC32(all chunks)         MCU: ACK
 *
 * The data is kept in RAM: writing it to flash is shown in poc_flash.
 */
#include "ut_common.h" /* ut_board_init(), huart2, hcrc */
#include <string.h>

#define BL_START          0x7FU
#define BL_DONE           0xD0U
#define BL_ACK            0x79U
#define BL_NAK            0x1FU
#define BL_CHUNK_SIZE     256U
#define BL_CRC_SIZE       4U
#define BL_CMD_TIMEOUT_MS 5000U
#define BL_MAX_RETRY      5U
#define POC_MAX_SIZE      (64U * 1024U) /* RAM that holds the received data */

typedef enum {
    BL_OK = 0,
    BL_ERR_TIMEOUT,
    BL_ERR_SIZE,
    BL_ERR_PROTOCOL,
    BL_ERR_CRC,
} bl_status_t;

static UART_HandleTypeDef *s_uart = &huart2;
/* One frame = chunk data followed by its CRC32 */
static uint8_t s_chunk[BL_CHUNK_SIZE + BL_CRC_SIZE] __attribute__((aligned(4)));
static uint8_t s_image[POC_MAX_SIZE] __attribute__((aligned(4)));

/* ----------------------------------------------------------------- CRC --- */

static uint32_t read_u32_le(const uint8_t *p)
{
    return (uint32_t)p[0] |
        ((uint32_t)p[1] << 8) |
        ((uint32_t)p[2] << 16) |
        ((uint32_t)p[3] << 24);
}

/* The CRC unit works on 32-bit words: buf is 4-byte aligned, len a multiple of 4 */
static uint32_t crc32_hw(const void *buf, uint32_t len)
{
    return HAL_CRC_Calculate(&hcrc, (uint32_t *)buf, len / 4U);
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

/* ------------------------------------------------------------ Transfer --- */

static bl_status_t receive_image(void)
{
    /* Step 2: how many bytes will come? */
    uint8_t header[4 + BL_CRC_SIZE] __attribute__((aligned(4)));

    /* Catching the header length and CRC32, expected length is 8  */
    if (uart_recv(header, sizeof(header), BL_CMD_TIMEOUT_MS) != HAL_OK) {
        return BL_ERR_TIMEOUT;
    }

    /* header length is 4 bytes from header[0..3]
     * CRC32 value is 4 bytes from header[4..7]
     * read_u32_le(&header[4]): get the CRC32 value in little-endian format sent by the host, which is stored in the last 4 bytes of the header.
     *
     * */
    if (crc32_hw(header, 4U) != read_u32_le(&header[4])) {
        uart_send(BL_NAK);
        return BL_ERR_CRC;
    }
    uint32_t size = read_u32_le(header);
    if (size == 0U || size > POC_MAX_SIZE) {
        uart_send(BL_NAK);
        return BL_ERR_SIZE;
    }
    uart_send(BL_ACK);

    /* Step 3: the data, one chunk at a time */
    uint32_t chunks = (size + BL_CHUNK_SIZE - 1U) / BL_CHUNK_SIZE; // How many 256 chunk to receive, rounded up
    for (uint32_t n = 0; n < chunks; n++) {
        uint32_t retry = 0;
        for (;;) {
            if (uart_recv(s_chunk, sizeof(s_chunk), BL_CMD_TIMEOUT_MS) == HAL_OK) {
                /* Keep only a chunk that arrived intact */
                if (crc32_hw(s_chunk, BL_CHUNK_SIZE) == read_u32_le(&s_chunk[BL_CHUNK_SIZE])) {
                    memcpy(&s_image[n * BL_CHUNK_SIZE], s_chunk, BL_CHUNK_SIZE);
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
        HAL_GPIO_TogglePin(USR_LED_GPIO_Port, USR_LED_Pin);
    }

    /* Step 4: is everything we kept equal to what the host sent? */
    uint8_t done[1 + BL_CRC_SIZE];
    if (uart_recv(done, sizeof(done), BL_CMD_TIMEOUT_MS) != HAL_OK || done[0] != BL_DONE) {
        uart_send(BL_NAK);
        return BL_ERR_PROTOCOL;
    }
    if (crc32_hw(s_image, chunks * BL_CHUNK_SIZE) != read_u32_le(&done[1])) {
        uart_send(BL_NAK);
        return BL_ERR_CRC;
    }
    uart_send(BL_ACK);
    return BL_OK;
}

int main(void)
{
    ut_board_init();

    while (1) {
        /* Step 1: wait for a host */
        uint8_t byte = 0;
        if (uart_recv(&byte, 1, 100) == HAL_OK && byte == BL_START) {
            uart_send(BL_ACK);
            if (receive_image() != BL_OK) {
                uart_drain(50);
            }
        }
    }
}
