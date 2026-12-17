/*
 * ut_common.h
 *
 * Minimal on-target unit test harness for the F446 UART bootloader.
 * Board setup mirrors Core/Src/main.c (HSI 16 MHz, USART2 115200 8N1 on the
 * ST-Link VCP, LD2 on PA5, hardware CRC), but lives here so every unit test
 * builds without Core/Src/main.c.
 *
 * Text results are printed as lines that the host script parses:
 *   UT_READY <name>        firmware booted, waiting for a command byte
 *   PASS <case>
 *   FAIL <case> line <n>: <expression>
 *   UT_END pass=<n> fail=<n>
 */
#ifndef UT_COMMON_H_
#define UT_COMMON_H_

#include "main.h"
#include "logger.h"
#include <stdbool.h>
#include <stdint.h>

extern UART_HandleTypeDef huart2;
extern CRC_HandleTypeDef hcrc;

void ut_board_init(void);

/* Text output: logger_puts(), started on ut_write() by ut_board_init() */

/* Raw UART helpers (blocking) */
void ut_print_u32(uint32_t value);  /* 0x%08lX */
void ut_print_dec(uint32_t value);
void ut_write(const void *buf, uint16_t len);
uint8_t ut_read_byte(void);         /* waits forever */
void ut_put_u32_le(uint32_t value); /* binary, little-endian */

/* Test bookkeeping */
void ut_begin(void);
void ut_case_start(const char *name);
void ut_case_fail(int line, const char *expr);
void ut_case_end(void);
void ut_end(void);

#define UT_CHECK(cond)                          \
    do {                                        \
        if (!(cond)) {                          \
            ut_case_fail(__LINE__, #cond);      \
        }                                       \
    } while (0)

#define UT_RUN(fn)              \
    do {                        \
        ut_case_start(#fn);     \
        fn();                   \
        ut_case_end();          \
    } while (0)

#endif /* UT_COMMON_H_ */
