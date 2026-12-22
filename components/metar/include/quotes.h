#pragma once
/* Short aviation quotes for the rooster screen. */

#define QUOTE_MAX_LEN 120

typedef struct {
    const char *text; /* without quotation marks */
    const char *by;
} quote_t;

int quotes_count(void);

/* Any index is fine; it wraps around. */
const quote_t *quote_get(unsigned index);
