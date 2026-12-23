#pragma once
/* Aviation quote of the day for the rooster screen. */
#include <time.h>

#define QUOTE_MAX_LEN 130

typedef struct {
    const char *text; /* without quotation marks */
    const char *by;   /* who said it, never empty; shown under the quote */
} quote_t;

int quotes_count(void);
const quote_t *quote_get(int index); /* 0 to quotes_count() - 1 */

/* The quote for the local date: the same one all day, and the same one every year. The
 * list is shorter than a year, so quotes come around again every few months. */
const quote_t *quote_for(time_t now);
