/* Tests for components/update/release.c. argv[1]: a real /releases response. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "release.h"

static int s_fail;
#define EXPECT(cond)                                                    \
    do {                                                                \
        if (!(cond)) {                                                  \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
            s_fail++;                                                   \
        }                                                               \
    } while (0)

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *b = malloc(n + 1);
    b[fread(b, 1, n, f)] = 0;
    fclose(f);
    return b;
}

int main(int argc, char **argv)
{
    EXPECT(release_compare("v0.0.5-m4", "0.0.4-m3") > 0);
    EXPECT(release_compare("0.0.4-m3", "v0.0.4") == 0);
    EXPECT(release_compare("v0.0.10", "v0.0.9") > 0);
    EXPECT(release_compare("v1.0.0", "v0.9.99") > 0);
    EXPECT(release_compare("v0.1.0", "v0.1.1") < 0);
    EXPECT(release_compare("garbage", "v0.0.1") < 0);
    EXPECT(release_compare("v0.0.1", "") > 0);
    int v[3];
    EXPECT(!release_parse_version("v1.2", v));
    EXPECT(!release_parse_version("v1.2.3x", v));
    EXPECT(release_parse_version("1.2.3+build", v) && v[0] == 1 && v[1] == 2 && v[2] == 3);

    release_t r;
    char *json = argc > 1 ? slurp(argv[1]) : NULL;
    EXPECT(json != NULL);
    if (json) {
        EXPECT(release_parse_json(json, &r));
        EXPECT(!strcmp(r.tag, "v0.0.4-m3"));
        EXPECT(strstr(r.url, "/releases/download/v0.0.4-m3/metar-desk-display.bin") != NULL);
        EXPECT(r.size > 100000);
        EXPECT(r.sha256[0] == 0xf5 && r.sha256[1] == 0xc4 && r.sha256[31] == 0x03);
        /* Without the digest the release is refused. */
        char *p = strstr(json, "\"sha256:f5c4");
        if (p) {
            memcpy(p + 1, "md5", 3);
            EXPECT(!release_parse_json(json, &r));
        }
        free(json);
    }
    EXPECT(!release_parse_json("{\"message\":\"Not Found\"}", &r));
    EXPECT(!release_parse_json("not json", &r));

    if (s_fail) {
        fprintf(stderr, "%d failures\n", s_fail);
        return 1;
    }
    printf("all release tests passed\n");
    return 0;
}
