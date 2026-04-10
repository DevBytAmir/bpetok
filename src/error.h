#pragma once
#include <stdarg.h>
#include <stdio.h>

#define ERR_LEN 256

static inline void set_error(char *err, const char *fmt, ...) {
    if (!err) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, ERR_LEN, fmt, ap);
    va_end(ap);
}
