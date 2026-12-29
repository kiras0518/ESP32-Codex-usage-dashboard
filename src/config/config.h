#pragma once

// ── LILYGO T-Display S3 board pins ───────────────────────────────────
// LCD pins (ST7789, 8-bit parallel) are defined via build_flags in
// platformio.ini for TFT_eSPI. Only board-level pins live here.

#define PIN_LCD_POWER  15   // must be HIGH or the LCD stays dark on battery
#define PIN_LCD_BL     38   // backlight, PWM-dimmable (LEDC)

#define PIN_BTN_BOOT   0
#define PIN_BTN_KEY    14

// Physical screen-edge mapping at TFT rotation 1. KEY is beside the top edge
// of the rendered UI; BOOT is beside the bottom edge.
#define PIN_BTN_TOP     PIN_BTN_KEY
#define PIN_BTN_BOTTOM  PIN_BTN_BOOT

// Landscape orientation: 320 wide x 170 high
#define SCREEN_W  320
#define SCREEN_H  170

// ── Colors (RGB565) ──────────────────────────────────────────────────
#define COL_BG           0x1086  // #101330
#define COL_TEXT         0xF7BF  // #F4F6FF
#define COL_MUTED        0xBE3D  // #BBC5EE
#define COL_ACCENT       0xC53F  // #C7A5FF
#define COL_SUCCESS      0x5FB8  // #59F5C3
#define COL_MODERATE     0x66DF  // #65D9FF
#define COL_WARNING      0xFEAB  // #FFD45A
#define COL_DANGER       0xFB31  // #FF668B
#define COL_DROP         0x757F  // #70AEFF
#define COL_TRACK        0x3A2E  // #394775
#define COL_HEADER       0x214A  // #252954
#define COL_BLUSH        0xFB13  // #FF639D
#define COL_SLEEP_BODY   0x8396  // #8073B6
#define COL_SLEEP_TEXT   0x94D8  // #909BC5

#define AP_SSID_DEFAULT  "ESP32-Claude-Dashboard"
#define AP_PASS_DEFAULT  "dashboard1"

#define CLAUDE_ORG_URL   "https://claude.ai/api/organizations"
#define CLAUDE_USAGE_FMT "https://claude.ai/api/organizations/%s/usage"

#define REFRESH_MS_DEFAULT  30000UL

#define PREFS_NS   "claude-dash"
#define PREFS_VER  3   // v3: added proxyUrl/proxyToken
