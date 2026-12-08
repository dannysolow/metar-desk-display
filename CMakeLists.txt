cmake_minimum_required(VERSION 3.16)

# Dependencies are vendored as git submodules (components/lvgl, third_party/esp-bsp)
# so builds are reproducible and don't need the ESP component registry.
set(ENV{IDF_COMPONENT_MANAGER} 0)

set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/esp-bsp/components/esp_lvgl_port"
    "${CMAKE_CURRENT_LIST_DIR}/third_party/esp-bsp/components/lcd_touch/esp_lcd_touch"
    "${CMAKE_CURRENT_LIST_DIR}/third_party/esp-bsp/components/lcd_touch/esp_lcd_touch_gt911")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(metar-desk-display)
