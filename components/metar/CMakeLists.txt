idf_component_register(
    SRCS "metar.c" "metar_view.c" "metar_json.c" "station.c" "taf_view.c" "sun.c" "greeting.c" "quotes.c" "metar_fixtures.c"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES json)
