#pragma once
#include <stdint.h>
#include <stdbool.h>

struct UsageBlock {
    uint8_t utilization;   // 0–100 usage percentage
    char    resetsAt[32];  // ISO 8601 reset timestamp, empty if unknown
    bool    available;     // false if no current reading exists
};

enum CodexActivity : uint8_t { ACT_UNKNOWN = 0, ACT_IDLE, ACT_RUNNING };

struct UsageData {
    bool       valid;
    bool       stale;
    uint8_t    activity;       // CodexActivity
    char       timestamp[20];  // Taipei time (UTC+8) of last fetch, e.g. "14:32:05"; "--:--:--" before NTP sync
    char       model[24];      // current model display name, e.g. "GPT"
    uint16_t   nextRefreshSec; // seconds until the proxy next fetches fresh (0 if unknown)
    UsageBlock fiveHour;
    UsageBlock sevenDay;
};
