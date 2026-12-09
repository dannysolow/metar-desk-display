#pragma once
/* GitHub release parsing and version comparison for over-the-air updates.
 * No ESP-IDF dependencies, so it is unit-tested in the simulator build. */
#include <stdbool.h>
#include <stddef.h>

#define RELEASE_ASSET "metar-desk-display.bin"

typedef struct {
    char tag[32];       /* "v0.0.5-m4" */
    char url[256];      /* browser_download_url of RELEASE_ASSET */
    long size;
    unsigned char sha256[32];
} release_t;

/* Parses GET /repos/{owner}/{repo}/releases/latest. False unless it has the OTA
 * asset with a size and a sha256 digest. */
bool release_parse_json(const char *json, release_t *out);

/* "v1.2.3-m4" or "1.2.3" -> 1, 2, 3. False if it doesn't start with a version. */
bool release_parse_version(const char *s, int v[3]);

/* <0, 0, >0 like strcmp, on the numeric part only ("-m4" labels are ignored).
 * Unparseable versions compare as older than anything. */
int release_compare(const char *a, const char *b);
