#pragma once
#include "lvgl.h"
/* Cycles through every real screen with sample data (4 s each), then returns to
 * `back`. Lets the screens be checked on the actual panel before live data exists. */
void screen_preview_start(lv_obj_t *back);
