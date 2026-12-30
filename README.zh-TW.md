# ESP32 Codex 使用量儀表板

[English](README.md) | 繁體中文

在 LILYGO T-Display S3 的 320×170 螢幕上，查看本機 Codex 的 5 小時及 7 天用量、重置倒數、模型與工作狀態。

```text
Codex 工作階段 (.jsonl) → Python Proxy → Wi-Fi → ESP32-S3
```

Proxy 讀取本機最新 32 個工作階段檔案。用量來自 Codex 寫入的配額快照，與 API 帳單無關。沒有配額紀錄時顯示 `--`。多個帳號共用同一資料夾時，讀值可能混合，請分開設定 `CODEX_HOME`。

## 快速開始

1. 在執行 Codex 的電腦上啟動 Python 3.10+ Proxy，設定專用權杖。
2. 用 PlatformIO 將韌體燒錄至 LILYGO T-Display S3。
3. 連上 `ESP32-Codex-Dashboard`，前往 `http://192.168.4.1` 設定 Wi-Fi、Proxy 網址和權杖。新版使用獨立設定區，升級後須重新設定。

[完整安裝步驟](docs/installation.zh-TW.md) · [按鍵和設定](docs/device-reference.zh-TW.md) · [Proxy API](proxy/README.md) · [疑難排解](docs/troubleshooting.zh-TW.md) · [隱私與安全](docs/security.zh-TW.md)

## 看懂畫面

深夜極光配色採深靛藍底，搭配像素動畫角色：待命時站立、思考時托腮、執行工具時奔跑、完成時跳躍，休眠時打瞌睡。圖格取自 Codex pet 的 spritesheet；要換角色，替換 `assets/mascot/spritesheet.webp`、執行 `python3 scripts/build_mascot.py`（需要 Pillow）後重新燒錄。用量頁以台北時間（UTC+8）顯示重置和更新時刻。下載後可用瀏覽器開啟[畫面預覽](docs/layout-preview.html)。

| 已用比例 | 顏色 |
| --- | --- |
| 0–30% | 薄荷綠 |
| 31–60% | 冰藍 |
| 61–80% | 金黃 |
| 81–100% | 玫瑰紅 |

## 建置與測試

```bash
pio run
python3 -m unittest discover -s scripts
python3 -m unittest discover -s proxy
```

[MIT](LICENSE)
