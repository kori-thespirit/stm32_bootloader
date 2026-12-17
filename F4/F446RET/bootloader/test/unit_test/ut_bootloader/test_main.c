/*
 * ut_bootloader/test_main.c
 *
 * Unit tests for the bootloader logic in Core/Src/bootloader.c:
 *   receive_image()  update session state machine (driven by the host script)
 *   app_is_valid()   application vector table check (on-target)
 * jump_to_app() is not covered here: it never returns. It is covered by the
 * end-to-end update with Core/Tools/uart_flash.py (see README.md).
 *
 * Commands (one byte from the host, then arguments little-endian):
 *   'R'                  reply ACK, run receive_image() (host speaks the update
 *                        protocol), then drain 50 ms and reply 0xA5 status:u8
 *                        (status = bl_status_t)
 *   'F' addr:u32 len:u32 reply crc32_hw over flash [addr, addr+len):u32
 *   'V'                  on-target app_is_valid() tests, PASS/FAIL lines + UT_END
 */
#include "ut_common.h"

/* Unit under test: included so its static functions can be called directly */
#include "bootloader.c"

#define UT_RESULT_MARK  0xA5U

static uint8_t s_vec[BL_CHUNK_SIZE] __attribute__((aligned(4)));

/* Erase the first app sector and program a vector table with sp/pc */
static bool program_vectors(uint32_t sp, uint32_t pc)
{
    memset(s_vec, 0xFF, sizeof(s_vec));
    memcpy(&s_vec[0], &sp, 4);
    memcpy(&s_vec[4], &pc, 4);
    return flash_erase_app(BL_CHUNK_SIZE) &&
           flash_write_chunk(BL_APP_ADDRESS, s_vec, BL_CHUNK_SIZE);
}

/* ------------------------------------------------------------ Cases --- */

static void test_app_invalid_when_erased(void)
{
    UT_CHECK(flash_erase_app(BL_CHUNK_SIZE));
    UT_CHECK(!app_is_valid());
}

static void test_app_valid_vectors(void)
{
    UT_CHECK(program_vectors(0x20020000U, 0x08008201U)); /* sp = top of 128 KB RAM */
    UT_CHECK(app_is_valid());
    UT_CHECK(program_vectors(0x2001FFB0U, 0x0807FFF1U)); /* last valid region of flash */
    UT_CHECK(app_is_valid());
}

static void test_app_invalid_stack_pointer(void)
{
    UT_CHECK(program_vectors(0x20000000U, 0x08008201U)); /* bottom of RAM: empty stack */
    UT_CHECK(!app_is_valid());
    UT_CHECK(program_vectors(0x20020004U, 0x08008201U)); /* above RAM */
    UT_CHECK(!app_is_valid());
    UT_CHECK(program_vectors(0x10000000U, 0x08008201U)); /* not SRAM */
    UT_CHECK(!app_is_valid());
}

static void test_app_invalid_reset_handler(void)
{
    UT_CHECK(program_vectors(0x20020000U, 0x08008200U)); /* thumb bit missing */
    UT_CHECK(!app_is_valid());
    UT_CHECK(program_vectors(0x20020000U, 0x08000201U)); /* inside the bootloader */
    UT_CHECK(!app_is_valid());
    UT_CHECK(program_vectors(0x20020000U, BL_APP_END | 1U)); /* past end of flash */
    UT_CHECK(!app_is_valid());
}

static void run_vector_tests(void)
{
    ut_begin();
    UT_RUN(test_app_invalid_when_erased);
    UT_RUN(test_app_valid_vectors);
    UT_RUN(test_app_invalid_stack_pointer);
    UT_RUN(test_app_invalid_reset_handler);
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

static void cmd_session(void)
{
    uart_send(BL_ACK); /* same answer as BL_START in bootloader_run() */
    bl_status_t st = receive_image();
    uart_drain(50);
    uart_send(UT_RESULT_MARK);
    uart_send((uint8_t)st);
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
    s_uart = &huart2; /* bootloader.c keeps its handles in statics */
    s_crc = &hcrc;
    logger_puts("\r\nUT_READY ut_bootloader\r\n");

    while (1) {
        switch (ut_read_byte()) {
        case 'R':
            cmd_session();
            break;
        case 'F':
            cmd_crc_of_flash();
            break;
        case 'V':
            run_vector_tests();
            break;
        default:
            break;
        }
    }
}
