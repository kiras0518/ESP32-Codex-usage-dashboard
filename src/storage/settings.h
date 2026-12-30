#pragma once
#include <stdint.h>
#include <stdbool.h>

struct Settings {
    char     wifiSsid[64];    // home WiFi SSID (needed for internet access)
    char     wifiPassword[64];
    char     apPassword[33];  // this device's AP password (min 8 chars)
    char     proxyUrl[160];   // usage proxy URL (http://... or https://...)
    char     proxyToken[96];  // Bearer token for the proxy
    uint32_t refreshMs;
    bool     showUsagePct;    // show primary utilization % (5h or 7d)
    bool     showProgressBar;
    bool     show7dPct;       // show 7-day utilization row
    bool     showResetTime;   // show next reset time
    uint8_t  schemaVersion;
    char     wifiSsidN[3][64];
    char     wifiPasswordN[3][64];
};

#define WIFI_SLOTS 4   // slot 0 = wifiSsid/wifiPassword, slots 1-3 = wifiSsidN[]

void      settingsInit();
Settings  settingsGet();
void      settingsSave(const Settings& s);
void      settingsReset();

// WiFi slot accessors (i in 0..WIFI_SLOTS-1)
const char* wifiSsidAt(const Settings& s, int i);
const char* wifiPassAt(const Settings& s, int i);
void        wifiSetSsidAt(Settings& s, int i, const char* ssid);
void        wifiSetPassAt(Settings& s, int i, const char* pass);
bool        wifiHasAnySsid(const Settings& s);
