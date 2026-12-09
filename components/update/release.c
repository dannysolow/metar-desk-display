#include "release.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parse_digest(const char *s, unsigned char out[32])
{
    if (strncmp(s, "sha256:", 7) != 0 || strlen(s) != 7 + 64) return false;
    s += 7;
    for (int i = 0; i < 32; i++) {
        int hi = hexval(s[2 * i]), lo = hexval(s[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = (unsigned char)(hi * 16 + lo);
    }
    return true;
}

bool release_parse_json(const char *json, release_t *out)
{
    memset(out, 0, sizeof *out);
    cJSON *root = cJSON_Parse(json);
    if (!root) return false;
    bool ok = false;
    const cJSON *tag = cJSON_GetObjectItemCaseSensitive(root, "tag_name");
    const cJSON *assets = cJSON_GetObjectItemCaseSensitive(root, "assets");
    const cJSON *draft = cJSON_GetObjectItemCaseSensitive(root, "draft");
    if (cJSON_IsString(tag) && cJSON_IsArray(assets) && !cJSON_IsTrue(draft) &&
        strlen(tag->valuestring) < sizeof out->tag) {
        snprintf(out->tag, sizeof out->tag, "%s", tag->valuestring);
        const cJSON *a;
        cJSON_ArrayForEach(a, assets) {
            const cJSON *name = cJSON_GetObjectItemCaseSensitive(a, "name");
            if (!cJSON_IsString(name) || strcmp(name->valuestring, RELEASE_ASSET) != 0) continue;
            const cJSON *url = cJSON_GetObjectItemCaseSensitive(a, "browser_download_url");
            const cJSON *size = cJSON_GetObjectItemCaseSensitive(a, "size");
            const cJSON *dig = cJSON_GetObjectItemCaseSensitive(a, "digest");
            if (cJSON_IsString(url) && strlen(url->valuestring) < sizeof out->url &&
                !strncmp(url->valuestring, "https://", 8) && cJSON_IsNumber(size) &&
                size->valuedouble > 0 && cJSON_IsString(dig) &&
                parse_digest(dig->valuestring, out->sha256)) {
                snprintf(out->url, sizeof out->url, "%s", url->valuestring);
                out->size = (long)size->valuedouble;
                ok = true;
            }
            break;
        }
    }
    cJSON_Delete(root);
    return ok;
}

bool release_parse_version(const char *s, int v[3])
{
    if (*s == 'v' || *s == 'V') s++;
    for (int i = 0; i < 3; i++) {
        if (*s < '0' || *s > '9') return false;
        char *end;
        long n = strtol(s, &end, 10);
        if (n < 0 || n > 9999) return false;
        v[i] = (int)n;
        s = end;
        if (i < 2) {
            if (*s != '.') return false;
            s++;
        }
    }
    return *s == 0 || *s == '-' || *s == '+';
}

int release_compare(const char *a, const char *b)
{
    int va[3], vb[3];
    bool pa = release_parse_version(a, va), pb = release_parse_version(b, vb);
    if (!pa || !pb) return (int)pa - (int)pb;
    for (int i = 0; i < 3; i++)
        if (va[i] != vb[i]) return va[i] < vb[i] ? -1 : 1;
    return 0;
}
