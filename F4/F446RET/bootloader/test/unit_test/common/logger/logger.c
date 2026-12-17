#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "logger.h"

static void (*p_log)(const void *buf, uint16_t len);

void logger_start(logger_output_t output)
{
    p_log = output;
}

/* The only place that calls p_log */
static void log_emit(const char *buf, size_t len)
{
    /* Local copy: p_log cannot change between the check and the call */
    void (*output)(const void *buf, uint16_t len) = p_log;

    if (output == NULL || len == 0U) {
        return;
    }
    if (len > UINT16_MAX) {
        len = UINT16_MAX;
    }
    output(buf, (uint16_t)len);
}

void logger_puts(const char *str)
{
    if (str != NULL) {
        log_emit(str, strlen(str));
    }
}

#ifdef LOGGER

#define LOG_NOTIFY_SIZE 80
#define LOG_END         COLOR_RESET "\n"
#define LOG_END_LEN     (sizeof(LOG_END) - 1U)

_Static_assert(LOG_BUFFER_SIZE >= 32 && LOG_BUFFER_SIZE <= UINT16_MAX,
               "LOG_BUFFER_SIZE out of range");

__attribute__((format(printf, 1, 2)))
static void error_notify(const char *fmt, ...)
{
    char buf[LOG_NOTIFY_SIZE];
    va_list args;

    va_start(args, fmt);
    int r = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (r < 0) {
        return;
    }
    log_emit(buf, strlen(buf)); /* vsnprintf always terminates buf */
}

/* need: full message length, avail: characters that fit (both without NUL) */
static void truncated_notify(int need, size_t avail)
{
    char buf[LOG_NOTIFY_SIZE];
    /* newlib-nano does not know %zu */
    int r = snprintf(buf, sizeof(buf), "Truncate, need:%d, avail:%lu\n",
                     need, (unsigned long)avail);
    if (r < 0) {
        return;
    }
    log_emit(buf, strlen(buf));
}

#endif /* LOGGER */

void logger_print(e_log_level_t level,const char *TAG, const char* str, ...)
{
#ifdef LOGGER
    char s[LOG_BUFFER_SIZE];
    const char *prefix;

    if (TAG != NULL && TAG[0] == '\0')
        return;
    if (level > LOG_LEVEL) /* a higher value is less severe */
        return;
    if (str == NULL) {
        error_notify("Error: format is NULL\n");
        return;
    }

    switch(level) {
        case LOG_LEVEL_ERROR:
            /* Append "\033[0;31m" (or RED color) with "E|", output is string "\033[0;31mE|" */
            prefix = ERROR_COLOR "E|"; 
            break;
        case LOG_LEVEL_WARNING:
            prefix = WARNING_COLOR "W|";
            break;
        case LOG_LEVEL_INFO:
            prefix = INFO_COLOR "I|";
            break;
        case LOG_LEVEL_DEBUG:
            prefix = DEBUG_COLOR "D|";
            break;
        case LOG_LEVEL_VERBOSE:
            prefix = VERBOSE_COLOR "V|";
            break;
        default:
            prefix = WHITE;
            break;
    }

    /* Color + level + TAG must leave room for 1 message character, LOG_END and NUL.
     * Checked before writing, so no later subtraction can wrap. */
    size_t len = strlen(prefix);
    size_t tag_len = (TAG != NULL) ? strlen(TAG) : 0U;
    size_t tag_max = sizeof(s) - len - 1U /* | */ - 1U /* at least 1 message character */ - LOG_END_LEN - 1U /* NUL */;
    if (tag_len > tag_max) {
        error_notify("Error: not enough space TAG:%lu, max:%lu\n",
                     (unsigned long)tag_len, (unsigned long)tag_max);
        return;
    }
    memcpy(s, prefix, len);
    if (TAG != NULL) {
        memcpy(&s[len], TAG, tag_len);
        len += tag_len;
        s[len++] = '|';
    }

    size_t msg_size = sizeof(s) - len - LOG_END_LEN; /* message and its NUL */
    va_list ParamList;
    va_start(ParamList, str);
    int r = vsnprintf(&s[len], msg_size, str, ParamList);
    va_end(ParamList);

    if (r < 0) {
        error_notify("Error when print debug, r:%d\n", r);
        return;
    }
    size_t msg_len = (size_t)r;
    if (msg_len >= msg_size) {
        msg_len = msg_size - 1U;
        truncated_notify(r, msg_len);
    }
    len += msg_len;
    memcpy(&s[len], LOG_END, LOG_END_LEN + 1U); /* with NUL */
    len += LOG_END_LEN;
    log_emit(s, len);
#else
    (void)level;
    (void)TAG;
    (void)str;
#endif
}
