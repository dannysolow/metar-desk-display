file(GLOB UI_FONTS "${CMAKE_CURRENT_LIST_DIR}/fonts/*.c")
idf_component_register(
    SRCS "ui.c" ${UI_FONTS}
    INCLUDE_DIRS "include"
    REQUIRES lvgl metar)
