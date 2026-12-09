#pragma once
/* All screens of the METAR display. Depends only on LVGL and the metar view model,
 * so it runs unchanged on the device and in the desktop simulator (sim/).
 * Call from the LVGL thread (on device: inside lvgl_port_lock). */
#include <stdbool.h>
#include "lvgl.h"
#include "metar_view.h"

typedef struct {
    void (*on_open_setup)(void);   /* gear on main screen, "Set up Wi-Fi" on no-Wi-Fi */
    void (*on_cancel_setup)(void); /* Cancel on the setup screen */
    void (*on_hw_test)(void);      /* "Hardware test" on the setup screen */
} ui_callbacks_t;

void ui_init(const ui_callbacks_t *cb);

/* Main weather screen. Call again whenever the data or the minute changes. */
void ui_show_main(const metar_view_t *v, bool wifi_ok);

/* ssid: network it can't reach. last: e.g. "Last report was VFR at 6:35 PM." (may be "") */
void ui_show_no_wifi(const char *icao, const char *time, const char *ssid, const char *last);

/* qr_payload: e.g. "WIFI:T:WPA;S:METAR-Setup-4F2A;P:abcd1234;;" */
void ui_show_setup(const char *qr_payload, const char *ap_ssid, const char *ap_pass, const char *url);

/* Progress line on the setup screen, e.g. "Checking Wi-Fi…". "" hides it. */
void ui_setup_status(const char *text);

/* Plain centred message, e.g. first boot "Getting weather for KVKX". */
void ui_show_message(const char *title, const char *body);
