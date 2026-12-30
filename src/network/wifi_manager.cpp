#include "wifi_manager.h"
#include "../config/config.h"
#include "../storage/settings.h"
#include <WiFi.h>
#include <WiFiMulti.h>
#include <Arduino.h>

static WiFiMulti g_multi;
static bool g_hasStation = false;

static void onWifiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED: Serial.println("[WiFi] client joined"); break;
        case ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED: Serial.println("[WiFi] DHCP assigned"); break;
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED: Serial.println("[WiFi] client left"); break;
        case ARDUINO_EVENT_WIFI_AP_STOP: Serial.println("[WiFi] AP stopped"); break;
        default: break;
    }
}

bool wifiStart() {
    const Settings s = settingsGet();
    bool hasSta = wifiHasAnySsid(s);
    static bool listening = false;  // setup() calls this again if the AP fails
    if (!listening) {
        WiFi.onEvent(onWifiEvent);
        listening = true;
    }
    Serial.printf("[WiFi] default password=%d, STA enabled=%d\n",
                  strcmp(s.apPassword, AP_PASS_DEFAULT) == 0, hasSta);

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
// Scanning leaves the setup AP's channel, so it stops while someone uses the
// portal. A phone that only sits on the hotspot must not block it: phones rejoin
// by themselves at boot. It just gets longer gaps, so the page can still load.
void wifiMaintain(bool portalInUse) {
    if (!g_hasStation || portalInUse || WiFi.status() == WL_CONNECTED) return;
    static uint32_t last = 0;
    uint32_t now = millis();
    uint32_t interval = WiFi.softAPgetStationNum() ? 15000 : 5000;
    if (last && now - last < interval) return;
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
