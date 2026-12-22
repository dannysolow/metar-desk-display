#pragma once
/* Aviation quote of the day for the rooster screen. */
#include <time.h>

#define QUOTE_MAX_LEN 120

typedef struct {
    const char *text; /* without quotation marks */
    const char *by;
} quote_t;

int quotes_count(void);
const quote_t *quote_get(int index); /* 0 to quotes_count() - 1 */

/* Same quote all day, a different one each day (local date), cycling through the list. */
const quote_t *quote_for(time_t now);
