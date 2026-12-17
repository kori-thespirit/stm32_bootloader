/*
 * ut_crc/test_main.c
 *
 * Unit tests for crc32_hw() and read_u32_le() in Core/Src/bootloader.c, which
 * use the STM32 hardware CRC unit, against the host CRC in Core/Tools/uart_flash.py.
 *
 * Commands (one byte from the host, then arguments little-endian):
 *   'K'                     on-target known-answer tests, PASS/FAIL lines + UT_END
 *   'C' len:u16 data[len]   reply crc32_hw(data):u32 (len multiple of 4, <= 1024)
 *                           reply 0xFFFFFFFF + 'E' if len is invalid
 *   'F' addr:u32 len:u32    reply crc32_hw over flash [addr, addr+len):u32
 */
#include "ut_common.h"
#include "test_data.h"

/* Unit under test: included so its static functions can be called directly */
#include "bootloader.c"

#define UT_CRC_MAX_LEN  1024U

static uint8_t s_buf[UT_CRC_MAX_LEN] __attribute__((aligned(4)));

/* ------------------------------------------------------------ Cases --- */

static void test_known_single_words(void)
{
    uint32_t w;
    w = 0x12345678U;
    UT_CHECK(crc32_hw(&w, 4U) == ut_crc_word_12345678);
    w = 0x00000000U;
    UT_CHECK(crc32_hw(&w, 4U) == ut_crc_word_zero);
    w = 0xFFFFFFFFU;
    UT_CHECK(crc32_hw(&w, 4U) == ut_crc_word_ones);
}

static void test_known_ramp_256(void)
{
    for (uint32_t i = 0; i < 256U; i++) {
        s_buf[i] = (uint8_t)i;
    }
    UT_CHECK(crc32_hw(s_buf, 256U) == ut_crc_ramp_256);
}

static void test_known_erased_1024(void)
{
    memset(s_buf, 0xFF, 1024U);
    UT_CHECK(crc32_hw(s_buf, 1024U) == ut_crc_ff_1024);
}

static void test_header_field_as_bootloader_sees_it(void)
{
    /* Size header as it arrives on the wire: 4 LE bytes, then CRC LE */
    uint8_t header[8] __attribute__((aligned(4))) = {
        0x00, 0x42, 0x00, 0x00,                 /* 16896 */
        0x38, 0x2F, 0xB0, 0x26,                 /* 0x26B02F38 */
    };
    UT_CHECK(read_u32_le(header) == 16896U);
    UT_CHECK(crc32_hw(header, 4U) == read_u32_le(&header[4]));
    header[0] ^= 0x01U;                         /* one flipped bit */
    UT_CHECK(crc32_hw(header, 4U) != read_u32_le(&header[4]));
}

static void test_no_state_between_calls(void)
{
    /* crc32_hw must reset the unit each time: same input, same result */
    uint32_t w = 0x12345678U;
    uint32_t first = crc32_hw(&w, 4U);
    uint32_t other = 0xCAFEBABEU;
    (void)crc32_hw(&other, 4U);
    UT_CHECK(crc32_hw(&w, 4U) == first);
}

static void test_read_u32_le(void)
{
    const uint8_t b[4] = {0x78, 0x56, 0x34, 0x12};
    UT_CHECK(read_u32_le(b) == 0x12345678U);
    const uint8_t m[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    UT_CHECK(read_u32_le(m) == 0xFFFFFFFFU);
}

static void run_known(void)
{
    ut_begin();
    UT_RUN(test_known_single_words);
    UT_RUN(test_known_ramp_256);
    UT_RUN(test_known_erased_1024);
    UT_RUN(test_header_field_as_bootloader_sees_it);
    UT_RUN(test_no_state_between_calls);
    UT_RUN(test_read_u32_le);
    ut_end();
}

/* --------------------------------------------------- Host commands --- */

static uint32_t read_u32_cmd(void)
{
    uint8_t b[4];
    for (int i = 0; i < 4; i++) {
        b[i] = ut_read_byte();
    }
    return read_u32_le(b);
}

static void cmd_crc_of_data(void)
{
    uint8_t lb[2];
    lb[0] = ut_read_byte();
    lb[1] = ut_read_byte();
    uint16_t len = (uint16_t)(lb[0] | (lb[1] << 8));

    if (len == 0U || len > UT_CRC_MAX_LEN || (len % 4U) != 0U) {
        ut_put_u32_le(0xFFFFFFFFU);
        ut_write("E", 1);
        return;
    }
    if (HAL_UART_Receive(&huart2, s_buf, len, 2000) != HAL_OK) {
        ut_put_u32_le(0xFFFFFFFFU);
        ut_write("E", 1);
        return;
    }
    ut_put_u32_le(crc32_hw(s_buf, len));
}

static void cmd_crc_of_flash(void)
{
    uint32_t addr = read_u32_cmd();
    uint32_t len = read_u32_cmd();
    ut_put_u32_le(crc32_hw((const void *)addr, len));
}

int main(void)
{
    ut_board_init();
    s_crc = &hcrc; /* bootloader.c keeps its CRC handle in a static */
    logger_puts("\r\nUT_READY ut_crc\r\n");

    while (1) {
        switch (ut_read_byte()) {
        case 'K':
            run_known();
            break;
        case 'C':
            cmd_crc_of_data();
            break;
        case 'F':
            cmd_crc_of_flash();
            break;
        default:
            break;
        }
    }
}
