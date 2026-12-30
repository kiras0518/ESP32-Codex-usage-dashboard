#include "api_service.h"
#include "../config/config.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "isrg_root_x1.h"
#include <string.h>
#include <Arduino.h>
#include <time.h>

// Wall-clock time of the last successful fetch, in the device's local zone
// (TZ=CST-8 is set in main.cpp, so this is Taipei time, UTC+8).
static void stampFetchTime(char* out, size_t len) {
    time_t now = time(nullptr);
    if (now < 1000000000L) { snprintf(out, len, "--:--:--"); return; }  // NTP not synced yet
    struct tm local;
    localtime_r(&now, &local);
    strftime(out, len, "%H:%M:%S", &local);
}

static void parseProxyBlock(JsonObject obj, UsageBlock& block) {
    if (obj.isNull()) { block.available = false; block.utilization = 0; block.resetsAt[0] = '\0'; return; }
    block.available   = obj["available"] | false;
    block.utilization = (uint8_t)min((int)(obj["utilization"] | 0), 100);
    snprintf(block.resetsAt, sizeof(block.resetsAt), "%s",
             (const char*)(obj["resetsAt"] | ""));
}

bool apiFetchProxy(UsageData& out, const char* url, const char* token, bool force) {
    out.valid = false;
    out.stale = false;
    if (!url || !url[0]) return false;

    // Append ?force=1 (or &force=1) so the proxy bypasses its cache and fetches
    // fresh from local session logs — used for the manual (button) refresh only.
    char reqUrl[200];
    if (force) {
        snprintf(reqUrl, sizeof(reqUrl), "%s%sforce=1", url, strchr(url, '?') ? "&" : "?");
        url = reqUrl;
    }

    bool https = strncmp(url, "https://", 8) == 0;

    WiFiClientSecure tlsClient;
    WiFiClient       plainClient;
    HTTPClient http;
    bool ok;
    if (https) {
        tlsClient.setCACert(ISRG_ROOT_X1);   // verifies e.g. *.ts.net (Let's Encrypt)
        ok = http.begin(tlsClient, url);
    } else {
        ok = http.begin(plainClient, url);
    }
    if (!ok) {
        Serial.printf("[Proxy] begin failed: %s\n", url);
        return false;
    }
    http.setTimeout(10000);
    http.addHeader("Accept", "application/json");
    if (token && token[0]) {
        char auth[112];
        snprintf(auth, sizeof(auth), "Bearer %s", token);
        http.addHeader("Authorization", auth);
    }

    int code = http.GET();
    if (code != 200) {
        Serial.printf("[Proxy] HTTP %d for %s\n", code, url);
        if (code < 0) Serial.printf("[Proxy] error: %s\n", http.errorToString(code).c_str());
        http.end();
        return false;
    }
    String body = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, body)) {
        Serial.println("[Proxy] JSON parse error");
        return false;
    }
    if (!(doc["valid"] | false)) {
        Serial.printf("[Proxy] upstream error: %s\n", (const char*)(doc["error"] | "unknown"));
        return false;
    }

    parseProxyBlock(doc["fiveHour"].as<JsonObject>(),     out.fiveHour);
    parseProxyBlock(doc["sevenDay"].as<JsonObject>(),     out.sevenDay);
    snprintf(out.model, sizeof(out.model), "%s", (const char*)(doc["model"] | ""));
    out.nextRefreshSec = (uint16_t)min((long)(doc["nextRefreshSec"] | 0), 65535L);

    const char* act = doc["activity"] | "";
    out.activity = strcmp(act, "running") == 0 ? ACT_RUNNING
                 : strcmp(act, "idle")    == 0 ? ACT_IDLE
                 :                               ACT_UNKNOWN;

    out.stale = doc["stale"] | false;
    if (out.stale) Serial.println("[Proxy] serving stale cache");

    stampFetchTime(out.timestamp, sizeof(out.timestamp));
    out.valid = true;
    return true;
}

static bool makeStatusUrl(const char* usageUrl, char* out, size_t outLen) {
    if (!usageUrl || !usageUrl[0] || outLen < 16) return false;
    snprintf(out, outLen, "%s", usageUrl);
    char* query = strchr(out, '?');
    if (query) *query = '\0';
    char* scheme = strstr(out, "://");
    char* host = scheme ? scheme + 3 : out;
    char* path = strchr(host, '/');
    if (!path) {
        size_t used = strlen(out);
        if (used + 7 >= outLen) return false;
        snprintf(out + used, outLen - used, "/status");
        return true;
    }
    char* lastSlash = strrchr(path, '/');
    size_t prefix = (size_t)(lastSlash - out + 1);
    if (prefix + 6 >= outLen) return false;
    snprintf(out + prefix, outLen - prefix, "status");
    return true;
}

bool apiFetchProxyStatus(DashboardStatus& out, const char* usageUrl, const char* token) {
    char url[200];
    if (!makeStatusUrl(usageUrl, url, sizeof(url))) return false;

    const bool https = strncmp(url, "https://", 8) == 0;
    WiFiClientSecure tlsClient;
    WiFiClient plainClient;
    HTTPClient http;
    bool ok;
    if (https) {
        tlsClient.setCACert(ISRG_ROOT_X1);
        ok = http.begin(tlsClient, url);
    } else {
        ok = http.begin(plainClient, url);
    }
    if (!ok) return false;
    http.setTimeout(1500);
    http.addHeader("Accept", "application/json");
    if (token && token[0]) {
        char auth[112];
        snprintf(auth, sizeof(auth), "Bearer %s", token);
        http.addHeader("Authorization", auth);
    }
    int code = http.GET();
    if (code != 200) { http.end(); return false; }
    String body = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, body)) return false;
    const char* state = doc["state"] | "idle";
    out.state = strcmp(state, "thinking") == 0 ? DASH_THINKING
              : strcmp(state, "working") == 0 ? DASH_WORKING
              : strcmp(state, "done") == 0 ? DASH_DONE
              : strcmp(state, "error") == 0 ? DASH_ERROR
              : DASH_IDLE;
    out.revision = doc["revision"] | 0;
    out.elapsedSec = doc["elapsedSec"] | 0;
    out.updatedAgoSec = doc["updatedAgoSec"] | 0;
    out.contextTokens = doc["contextTokens"] | 0;
    out.contextWindow = doc["contextWindow"] | 0;
    out.metricsAgeSec = doc["metricsAgeSec"] | 0;
    out.activeCount = (uint8_t)min((int)(doc["activeCount"] | 0), 255);
    out.contextPct = (uint8_t)min((int)(doc["contextPct"] | 0), 100);
    out.metricsAvailable = doc["metricsAvailable"] | false;
    out.tasksDone = (uint16_t)min((long)(doc["tasks"]["done"] | 0), 65535L);
    out.tasksTotal = (uint16_t)min((long)(doc["tasks"]["total"] | 0), 65535L);
    snprintf(out.project, sizeof(out.project), "%s", (const char*)(doc["project"] | ""));
    snprintf(out.model, sizeof(out.model), "%s", (const char*)(doc["model"] | ""));
    snprintf(out.tool, sizeof(out.tool), "%s", (const char*)(doc["tool"] | ""));
    snprintf(out.target, sizeof(out.target), "%s", (const char*)(doc["target"] | ""));
    snprintf(out.message, sizeof(out.message), "%s", (const char*)(doc["message"] | ""));
    return true;
}
