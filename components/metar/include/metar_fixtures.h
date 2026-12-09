#pragma once
#include "metar.h"

/* Sample reports for the simulator, unit tests and the on-device screen preview.
 * Times are UTC epoch seconds. */
time_t fx_utc(int y, int mon, int d, int h, int min);

typedef struct {
    const char *name;  /* file name stem */
    metar_t metar;
    time_t now;
} fixture_t;

/* Fills the table and returns the count. */
int fixtures_all(const fixture_t **out);
