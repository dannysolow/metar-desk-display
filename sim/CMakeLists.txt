# Desktop simulator: renders every screen with fixture METARs to PNG files, and
# runs the METAR formatting unit tests. No SDL or display needed.
#   cmake -S sim -B build-sim && cmake --build build-sim && ctest --test-dir build-sim
#   build-sim/render_screens out/       # writes out/*.png
cmake_minimum_required(VERSION 3.16)
project(metar_sim C)
set(CMAKE_C_STANDARD 11)

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
set(LVGL_DIR ${ROOT}/components/lvgl)

file(GLOB_RECURSE LVGL_SRC ${LVGL_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SRC})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)

add_library(cjson STATIC ${ROOT}/third_party/cJSON/cJSON.c)
target_include_directories(cjson PUBLIC ${ROOT}/third_party/cJSON)

add_library(metar STATIC ${ROOT}/components/metar/metar.c ${ROOT}/components/metar/metar_view.c
    ${ROOT}/components/metar/metar_json.c ${ROOT}/components/metar/station.c ${ROOT}/components/metar/taf_view.c ${ROOT}/components/metar/sun.c ${ROOT}/components/metar/greeting.c ${ROOT}/components/metar/quotes.c
    ${ROOT}/components/metar/metar_fixtures.c)
target_include_directories(metar PUBLIC ${ROOT}/components/metar/include)
target_link_libraries(metar PRIVATE cjson)
target_link_libraries(metar PUBLIC m)
target_compile_options(metar PRIVATE -Wall -Wextra -Werror)

file(GLOB UI_FONTS ${ROOT}/components/ui/fonts/*.c)
add_library(ui STATIC ${ROOT}/components/ui/ui.c ${ROOT}/components/ui/splash_img.c ${ROOT}/components/ui/rooster_img.c ${UI_FONTS})
target_include_directories(ui PUBLIC ${ROOT}/components/ui/include)
target_link_libraries(ui PUBLIC lvgl metar)
set_source_files_properties(${ROOT}/components/ui/ui.c PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wno-unused-parameter")

add_executable(render_screens render_screens.c)
target_link_libraries(render_screens ui)
target_compile_definitions(render_screens PRIVATE FIXTURE_DIR="${CMAKE_CURRENT_LIST_DIR}/fixtures")

enable_testing()
add_executable(test_metar test_metar.c)
target_link_libraries(test_metar metar)
add_test(NAME metar COMMAND test_metar ${CMAKE_CURRENT_LIST_DIR}/fixtures/taf_kadw_kdca.json)

add_library(update STATIC ${ROOT}/components/update/release.c)
target_include_directories(update PUBLIC ${ROOT}/components/update/include)
target_link_libraries(update PRIVATE cjson)
target_compile_options(update PRIVATE -Wall -Wextra -Werror)
add_executable(test_release test_release.c)
target_link_libraries(test_release update)
add_test(NAME release COMMAND test_release ${CMAKE_CURRENT_LIST_DIR}/fixtures/release_latest.json)
