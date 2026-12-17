#ifndef _LOGGER_H_
#define _LOGGER_H_

#include <stdint.h>
#include "color.h"

/* Messages at this level and more severe are printed: LOG_LEVEL_INFO shows
 * ERROR, WARNING and INFO; LOG_LEVEL_VERBOSE shows all. */
#ifndef LOG_LEVEL
#define LOG_LEVEL LOG_LEVEL_ERROR
#endif

#define ERROR_COLOR     RED
#define WARNING_COLOR   YELLOW
#define INFO_COLOR      BLUE
#define DEBUG_COLOR     CYAN
#define VERBOSE_COLOR   GREEN

/* Prefixed on purpose: the HAL has an ERROR enumerator and CubeMX builds with -DDEBUG */
/* Most severe first: the filter in logger_print() depends on this order */
typedef enum log_level  {
    LOG_LEVEL_ERROR = 1,
    LOG_LEVEL_WARNING,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_VERBOSE,
}e_log_level_t;

#define LGE(STR, ...) (logger_print(LOG_LEVEL_ERROR,   TAG, (STR), ##__VA_ARGS__))
#define LGW(STR, ...) (logger_print(LOG_LEVEL_WARNING, TAG, (STR), ##__VA_ARGS__))
#define LGI(STR, ...) (logger_print(LOG_LEVEL_INFO,    TAG, (STR), ##__VA_ARGS__))
#define LGD(STR, ...) (logger_print(LOG_LEVEL_DEBUG,   TAG, (STR), ##__VA_ARGS__))
#define LGV(STR, ...) (logger_print(LOG_LEVEL_VERBOSE, TAG, (STR), ##__VA_ARGS__))

/* One formatted line: color, level, TAG, message, color reset, newline and NUL */
#ifndef LOG_BUFFER_SIZE
#define LOG_BUFFER_SIZE 100
#endif

/* Output function: send len bytes of buf, e.g. through HAL_UART_Transmit */
typedef void (*logger_output_t)(const void *buf, uint16_t len);

/* Set the output function, call once the UART is ready. NULL turns all output off. */
void logger_start(logger_output_t output);

/* Formatted log line. Does nothing unless LOGGER is defined when building logger.c. */
void logger_print(e_log_level_t level, const char *TAG, const char* str, ...)
    __attribute__((format(printf, 3, 4)));

/* Send a string unchanged: no level filter, color, TAG, newline or buffer limit.
 * Works without LOGGER. */
void logger_puts(const char *str);

#endif /* _LOGGER_H_ */
