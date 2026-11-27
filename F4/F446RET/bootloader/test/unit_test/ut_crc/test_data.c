/*
 * ut_crc/test_data.c
 *
 * Known-answer vectors for the STM32 hardware CRC32
 * (poly 0x04C11DB7, init 0xFFFFFFFF, 32-bit LE words, no reflection, no final XOR).
 * Expected values computed with crc32_hw() in Core/Tools/uart_flash.py.
 */
#include "test_data.h"

const uint32_t ut_crc_word_12345678 = 0xDF8A8A2BU;  /* bytes 78 56 34 12 */
const uint32_t ut_crc_word_zero     = 0xC704DD7BU;  /* 00 00 00 00 */
const uint32_t ut_crc_word_ones     = 0x00000000U;  /* FF FF FF FF */
const uint32_t ut_crc_ramp_256      = 0xB7EC66F4U;  /* bytes 0x00..0xFF */
const uint32_t ut_crc_size_16896    = 0x26B02F38U;  /* header field: size = 16896 */
const uint32_t ut_crc_ff_1024       = 0xD000A3E2U;  /* 1024 x 0xFF (erased flash) */
