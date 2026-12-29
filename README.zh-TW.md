# ESP32 Codex 用量顯示器

**[第一次安裝，從這裡開始](docs/installation.zh-TW.md)** · [English](README.md) · [故障排除](docs/troubleshooting.zh-TW.md)

用 LILYGO T-Display S3 查看 Codex 的 5 小時與 7 天**已用額度**、重置時間和最近任務狀態。Mac 上的 Python 代理負責抓取資料，開發板透過 Wi-Fi 顯示結果。請讓 Mac 保持喚醒並持續執行代理。

| 目前進度 | 下一步 |
|---|---|
| 剛拿到開發板 | [從安裝工具和燒錄開始](docs/installation.zh-TW.md) |
| 已燒錄，尚未配網 | 從安裝指南第 3 步啟動代理，再用手機設定 Wi-Fi |
| 已配對，Mac 剛重開機 | 重跑第 3 步，沿用原金鑰。若代理已啟動，直接做第 4、6 步 |

教學使用 macOS、Python 3.9 以上和 2.4 GHz Wi-Fi。無須安裝 Syrtis、Claude hooks 或填寫 Cookie。

限可信任的區網使用。HTTP 會明文傳送資料與配對金鑰。首次配網請更換熱點密碼，請勿將代理開放至網際網路。

[按鍵與畫面](docs/device-reference.zh-TW.md) · [代理設定](proxy/README.md) · [MIT 授權](LICENSE)
