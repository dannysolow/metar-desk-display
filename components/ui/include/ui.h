#pragma once
/* All screens of the METAR display. Depends only on LVGL and the metar view model,
 * so it runs unchanged on the device and in the desktop simulator (sim/).
 * Call from the LVGL thread (on device: inside lvgl_port_lock). */
#include <stdbool.h>
#include "lvgl.h"
#include "metar_view.h"
#include "quotes.h"
#include "sun.h"
#include "taf.h"

typedef struct {
    void (*on_open_setup)(void);   /* gear on main screen, "Set up Wi-Fi" on no-Wi-Fi */
    void (*on_cancel_setup)(void); /* Cancel on the setup screen */
    void (*on_hw_test)(void);      /* "Hardware test" on the setup screen */
    void (*on_tap)(void);          /* a tap anywhere else on the weather screens */
} ui_callbacks_t;

void ui_init(const ui_callbacks_t *cb);

#define UI_MAX_PAGES 4

/* Which of the rotating screens is up (dots in the bottom strip). pages 0 hides them. */
typedef struct {
    int page, pages;
} ui_pager_t;

/* Main weather screen. Call again whenever the data or the minute changes. */
void ui_show_main(const metar_view_t *v, bool wifi_ok);
void ui_main_set_pager(ui_pager_t pg);

/* Forecast screen. source: "Andrews (KADW) for Potomac Airfield". */
void ui_show_taf(const taf_view_t *v, const char *source, const char *clock, const char *date,
                 ui_pager_t pg);

/* Daylight screen. place: "Potomac Airfield (KVKX)". */
void ui_show_sun(const sun_view_t *v, const char *place, const char *clock, const char *date,
                 ui_pager_t pg);

/* Rooster pilot with an aviation quote. */
void ui_show_quote(const quote_t *q, const char *clock, const char *date, ui_pager_t pg);

/* ssid: network it can't reach. last: e.g. "Last report was VFR at 6:35 PM." (may be "") */
void ui_show_no_wifi(const char *icao, const char *time, const char *ssid, const char *last);

/* qr_payload: e.g. "WIFI:T:WPA;S:METAR-Setup-4F2A;P:abcd1234;;" */
void ui_show_setup(const char *qr_payload, const char *ap_ssid, const char *ap_pass, const char *url);

/* Progress line on the setup screen, e.g. "Checking Wi-Fi…". "" hides it. */
void ui_setup_status(const char *text);

/* Small diagnostics under the QR code (version, uptime, memory, last fetch). */
void ui_setup_info(const char *text);

/* Welcome picture shown for a few seconds at power-up. name: "Matt" (shown as
 * "Captain Matt"). A tap calls on_tap. */
void ui_show_splash(const char *name);

/* Plain centred message, e.g. first boot "Getting weather for KVKX". */
void ui_show_message(const char *title, const char *body);
