#pragma once
#include "lvgl.h"
/* Hardware test screen (grid, touch dots, stress test, screen preview).
 * on_exit runs when the Exit button is tapped. */
void bringup_ui_show(void (*on_exit)(void));
