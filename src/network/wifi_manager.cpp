#include "wifi_manager.h"
#include "../config/config.h"
#include "../storage/settings.h"
#include <WiFi.h>
#include <WiFiMulti.h>
#include <Arduino.h>

static WiFiMulti g_multi;
static bool g_hasStation = false;

bool wifiStart() {
    const Settings s = settingsGet();
    bool hasSta = wifiHasAnySsid(s);

    g_hasStation = false;
    if (!WiFi.mode(hasSta ? WIFI_AP_STA : WIFI_AP) ||
        !WiFi.softAP(AP_SSID_DEFAULT, s.apPassword, 6, false) ||
        WiFi.softAPSSID() != AP_SSID_DEFAULT) {
        Serial.println("[WiFi] AP startup failed");
        return false;
    }
    Serial.printf("[WiFi] AP %s @ %s, channel %d\n", AP_SSID_DEFAULT,
                  WiFi.softAPIP().toString().c_str(), WiFi.channel());

    if (hasSta) {
        WiFi.setAutoReconnect(true);
        int n = 0;
        for (int i = 0; i < WIFI_SLOTS; i++) {
            const char* ssid = wifiSsidAt(s, i);
            if (ssid[0] && g_multi.addAP(ssid, wifiPassAt(s, i))) n++;
        }
        g_hasStation = n > 0;
        Serial.printf("[WiFi] %d network(s) configured — connecting to the strongest in range\n", n);
    }
    return true;
}

// (Re)connect to the best configured network. Cheap when already connected;
// re-scans (blocking ~2-6 s) at most every 5 s while disconnected, so a moved
// device automatically switches to whichever saved network is now in range.
void wifiMaintain() {
    // WiFiMulti scans even with no saved networks. Keep setup on one channel.
    if (!g_hasStation || WiFi.status() == WL_CONNECTED) return;
    static uint32_t last = 0;
    uint32_t now = millis();
    if (last && now - last < 5000) return;
    last = now;
    g_multi.run(6000);
}

bool wifiIsConnected() {
    return WiFi.status() == WL_CONNECTED;
}

void wifiStop() {
    WiFi.softAPdisconnect(true);
    WiFi.disconnect(true);
}
