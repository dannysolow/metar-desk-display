# metar-desk-display

Desk aviation-weather display for one airport, on a Waveshare ESP32-S3-Touch-LCD-7
(800x480 RGB LCD, GT911 touch, 8 MB PSRAM). Shows the current METAR from
aviationweather.gov with a big flight-category block, set up from a phone via a
captive portal, and updates itself from GitHub Releases with automatic rollback.

## Status

| Milestone | What | State |
|---|---|---|
| M0 | Project scaffold, CI, display + touch bring-up, drift stress test | in progress |
| M1 | All screens in a desktop simulator | |
| M2 | Live METAR + clock on device | |
| M3 | Captive-portal Wi-Fi + airport setup | |
| M4 | OTA from GitHub Releases + rollback | |
| M5 | 48 h soak, error-state polish | |

## Build

ESP-IDF v5.5.6. Dependencies are git submodules, so the component registry isn't needed.

```sh
git clone --recursive https://github.com/dannysolow/metar-desk-display
cd metar-desk-display
. $IDF_PATH/export.sh
idf.py build flash monitor
```

CI builds every push and PR. To release, bump `version.txt` in a PR; when it merges, CI tags it and publishes a release with a flash-ready image.
To flash without installing anything, see [docs/flashing.md](docs/flashing.md).

## Layout

- `components/board`: pins, CH422G expander, RGB panel (bounce buffers), GT911, LVGL port
- `main`: app entry; M0 hardware test screen and drift stress test
- `components/lvgl`, `third_party/esp-bsp`: pinned submodules (LVGL 9.4.0, esp_lvgl_port, GT911 driver)

## Screen drift

ESP32-S3 RGB panels can shift during Wi-Fi and flash writes. Mitigations in
`sdkconfig.defaults` and `components/board/board.c`: bounce buffers in SRAM, code and
rodata executed from PSRAM, 64 B cache lines, 1 kHz tick, RGB ISR in IRAM, panel
created on core 1 away from Wi-Fi, pixel clock lowered during flash writes, and
restart-on-VSYNC as a safety net.
