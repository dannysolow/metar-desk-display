#pragma once
/* Phone setup: a temporary hotspot with a captive page where the owner picks a
 * Wi-Fi network, the airport and the time zone. The display checks the network
 * and the airport before saving anything. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PORTAL_OFF,
    PORTAL_WAITING,   /* hotspot up, waiting for the phone */
    PORTAL_CHECKING,  /* joining the network / looking up the airport */
    PORTAL_FAILED,    /* last attempt failed; message says why; waiting again */
    PORTAL_SAVED,     /* settings saved; the display should restart */
} portal_state_t;

typedef struct {
    char ssid[33];
    char pass[16];
    char url[32];
    char qr[96];      /* WIFI: payload for the QR code */
    char err[64];     /* why portal_start failed, e.g. "web page: ESP_ERR_HTTPD_TASK" */
} portal_info_t;

/* Blocking for ~3 s (scans first). Call from a normal task, not the LVGL task. */
bool portal_start(portal_info_t *info);
void portal_stop(void);

/* State plus a one-line message for the device screen. seq changes on every update. */
portal_state_t portal_status(char *msg, size_t len, uint32_t *seq);

/* Seconds since the phone last loaded anything. */
uint32_t portal_idle_seconds(void);
