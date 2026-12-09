idf_component_register(
    SRCS "metar.c" "metar_view.c" "metar_json.c" "station.c" "metar_fixtures.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES json)
