# Device reference

## Display states

| Screen | Shown when |
| --- | --- |
| **Idle** | No live Codex activity; shows primary 5-hour or fallback 7-day usage |
| **Thinking** | Codex is processing a prompt; shows elapsed time, context tokens, and model |
| **Working** | A tool is running; shows a generic Tool label and elapsed time |
| **Done** | A session completed; shown briefly as an acknowledgement |
| **Stopped** | Codex reports an error/failure; dismiss with a button |
| **Usage** | Manual detail page with 5-hour and 7-day cards (percent, bar, countdown, reset time) and last update in Taipei time |
| **Offline** | Configured Proxy is unreachable; last usage data is retained |
| **Sleep** | Manual sleep or ten minutes without interaction |


## Physical buttons

| Button | Short press | Hold for one second |
| --- | --- | --- |
| Top / KEY (GPIO 14) | Toggle the Usage detail screen | Force an immediate usage refresh |
| Bottom / BOOT (GPIO 0) | Sleep or wake the display | Cycle brightness: 100% → 60% → 25% → 5% |

Holding both buttons suppresses the individual button actions. Sleep temporarily
uses 5% backlight and restores the selected brightness after wake. New live
Thinking/Working activity brings the display back to the main view.

## Portal settings

The portal is served at `http://192.168.4.1` and accepts requests only through the
device AP. Secret values are write-only and are not returned by `GET /api/settings`.
The page is in Traditional Chinese.

| Setting | Default / limits | Purpose |
| --- | --- | --- |
| 連接 Wi-Fi (Wi-Fi networks) | Up to four slots | Station networks; strongest configured network is selected |
| 代理網址 (proxy URL) | Empty | Full `/usage` endpoint |
| 配對金鑰 (proxy token) | Empty | Proxy `AUTH_TOKEN`; never echoed by the portal |
| 用量更新間隔 (refresh interval) | 30 s; 5–3,600 s | Device usage polling interval |
| 設定熱點密碼 (hotspot password) | `dashboard1`; minimum 8 characters | Password for the device AP |
| 主要用量百分比 (primary %) | Enabled | Show 5-hour or fallback 7-day percentage |
| 進度條 (progress bar) | Enabled | Show usage bars |
| 7 天用量 (7-day %) | Enabled | Show the 7-day row on the detail screen |
| 額度重置時間 (reset time) | Enabled | Show reset countdowns |

## Portal API

All routes below require an AP-origin request:

| Method | Route | Purpose |
| --- | --- | --- |
| `GET` | `/` | Portal HTML |
| `GET` | `/api/settings` | Current non-secret settings |
| `POST` | `/api/settings` | Validate and save settings |
| `GET` | `/api/status` | Current usage, dashboard state, and screen |
| `GET` | `/api/mascot?name=` | Mascot frame for the page preview |
| `POST` | `/api/refresh` | Request an immediate device fetch |
| `POST` | `/api/reset` | Restore firmware defaults |
| `POST` | `/api/restart` | Restart after a short delay |

[Proxy API](../proxy/README.md) · `/health` · `/usage` · `/status`
