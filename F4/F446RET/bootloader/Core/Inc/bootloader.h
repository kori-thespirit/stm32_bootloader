/*
 * bootloader.h
 *
 * Simple UART bootloader for STM32F446RE (Nucleo-F446RE, USART2 / ST-Link VCP).
 *
 * Flash layout:
 *   0x08000000 - 0x08007FFF  bootloader (sectors 0-1, 32 KB)
 *   0x08008000 - 0x0807FFFF  application (sectors 2-7, 480 KB)
 *
 * Protocol (host -> MCU / MCU -> host), every reply is ACK or NAK.
 * All multi-byte fields are little-endian. CRC = STM32 hardware CRC32
 * (poly 0x04C11DB7, init 0xFFFFFFFF, fed 32-bit words, no reflection, no final XOR).
 *   1. host: BL_START                          MCU: ACK
 *   2. host: size (u32) + CRC(size)            MCU: check, erase needed sectors, ACK
 *                                                   (NAK = bad CRC / bad size / erase error)
 *   3. host: BL_CHUNK_SIZE bytes + CRC(chunk)  MCU: check CRC, program + verify, ACK
 *                                                   (NAK = timeout / bad CRC / write error -> resend)
 *      repeated ceil(size / BL_CHUNK_SIZE) times, last chunk padded with 0xFF
 *   4. host: BL_DONE + CRC(whole padded image) MCU: CRC over the app flash, ACK and jump
 *                                                   (NAK = mismatch, stay in bootloader)
 */

#ifndef INC_BOOTLOADER_H_
#define INC_BOOTLOADER_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

#define BL_APP_ADDRESS      0x08008000U
#define BL_APP_END          0x08080000U                 /* end of 512 KB flash */
#define BL_APP_MAX_SIZE     (BL_APP_END - BL_APP_ADDRESS)

#define BL_START            0x7FU
#define BL_DONE             0xD0U
#define BL_ACK              0x79U
#define BL_NAK              0x1FU

#define BL_CHUNK_SIZE       256U    /* multiple of 4: CRC unit is a 32-bit word */
#define BL_CRC_SIZE         4U
#define BL_BOOT_WAIT_MS     2000U   /* window after reset to catch BL_START */
#define BL_CMD_TIMEOUT_MS   5000U   /* max wait for size / chunk / done from host */
#define BL_MAX_RETRY        5U      /* NAKs in a row before giving up a session */

/* Wait for a host, update if one connects, otherwise jump to the application.
 * Never returns. */
void bootloader_run(UART_HandleTypeDef *huart, CRC_HandleTypeDef *hcrc);

#ifdef __cplusplus
}
#endif

#endif /* INC_BOOTLOADER_H_ */
