#pragma once
/* Wi-Fi station, clock sync and HTTPS GET. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void net_init(void);                                   /* once, before anything else */
void net_connect(const char *ssid, const char *pass);  /* keeps retrying in the background */
bool net_connected(void);
uint32_t net_down_seconds(void);                       /* 0 while connected */
bool net_time_synced(void);

/* GET url into buf (NUL-terminated). Returns body length, or -1 on any failure
 * (network, TLS, non-200, too big). */
int net_https_get(const char *url, char *buf, size_t cap);
