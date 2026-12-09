#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    volatile bool running;
    volatile bool finished;
    volatile bool pclk_drop;        /* lower pixel clock around flash writes */
    /* Which steps run, so a stutter can be pinned on one of them. */
    volatile bool do_flash, do_nvs, do_scan, do_hotspot, do_psram;
    volatile const char *phase;     /* step running right now, shown on screen */
    volatile uint32_t elapsed_s;
    volatile uint32_t flash_cycles; /* 64 KB erase + write + verify */
    volatile uint32_t flash_errors;
    volatile uint32_t nvs_commits;
    volatile uint32_t wifi_scans;
    volatile uint32_t ap_toggles;
    volatile uint32_t psram_copies_mb;
    volatile uint32_t min_free_internal;
} stress_stats_t;

#define STRESS_DURATION_S (30 * 60)

extern stress_stats_t g_stress;

void stress_test_init(void);  /* Wi-Fi driver bring-up, call once */
void stress_test_start(void);
void stress_test_stop(void);
