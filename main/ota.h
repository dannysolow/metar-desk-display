#pragma once
/* Over-the-air updates from the repo's latest GitHub release. */
#include <stdbool.h>
#include <stddef.h>

typedef enum { OTA_UP_TO_DATE, OTA_FAILED, OTA_INSTALLED } ota_result_t;

/* Called during the download with the new tag and 0-100. */
typedef void (*ota_progress_fn)(const char *tag, int pct);

/* Once at boot: if the last update was rolled back, remember its version so it
 * isn't downloaded again. */
void ota_boot(void);

/* True while the running build hasn't proven itself yet (first boot after an update). */
bool ota_pending_verify(void);

/* Checks the latest release; if it's newer, downloads, verifies the SHA-256 and sets it
 * to boot next. OTA_INSTALLED means: restart now. buf is scratch space (>= 16 KB). */
ota_result_t ota_check(char *buf, size_t cap, ota_progress_fn progress);
