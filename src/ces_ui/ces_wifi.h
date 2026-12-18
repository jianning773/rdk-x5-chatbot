/**
 * @file ces_wifi.h
 * @brief Wi-Fi scan/connect through NetworkManager for the settings panel.
 */

#ifndef CES_WIFI_H
#define CES_WIFI_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CES_WIFI_SSID_MAX 64
#define CES_WIFI_SEC_MAX  16
#define CES_WIFI_MAX_AP   24

typedef struct {
    char    ssid[CES_WIFI_SSID_MAX];
    char    sec[CES_WIFI_SEC_MAX];
    int16_t signal;
    bool    secure;
    bool    active;
    bool    known; /* a saved NetworkManager profile exists for this SSID */
} CES_WIFI_AP_T;

/* Seeds the current SSID; safe to call once at startup. */
void ces_wifi_init(void);

/* Kicks a background rescan; calls while one is running are ignored. */
void ces_wifi_scan(void);

/* Increments each time a scan finishes with fresh results. */
int ces_wifi_scan_gen(void);

bool ces_wifi_scan_busy(void);

/* Copies the latest scan results; returns the number of entries. */
int ces_wifi_get_aps(CES_WIFI_AP_T *out, int max);

/* Starts a background connect. Returns false when one is already running. */
bool ces_wifi_connect(const char *ssid, const char *password);

/* Connects using the NetworkManager-saved profile (stored password). */
bool ces_wifi_connect_known(const char *ssid);

/* Generation increments on completion; status: 0 idle, 1 running, 2 ok, 3 failed. */
int ces_wifi_conn_gen(void);
int ces_wifi_conn_status(void);
const char *ces_wifi_conn_ssid(void);

/* Last known active SSID ("" when unknown). */
const char *ces_wifi_current_ssid(void);

#ifdef __cplusplus
}
#endif

#endif /* CES_WIFI_H */
