# 安裝 ESP32 Codex 儀表板

準備 LILYGO T-Display S3、USB-C 資料線、PlatformIO、Python 3.10+ 和可互通的區域網路。在執行 Codex 的電腦上操作。

```bash
git clone https://github.com/kiras0518/ESP32-Codex-usage-dashboard.git
cd ESP32-Codex-usage-dashboard
pio run
```

第一次建置會自動下載 `platformio.ini` 宣告的 ESP32 toolchain 與函式庫。

## 找到序列埠並燒錄

保持開發板連線，先列出目前序列埠：

```bash
pio device list
pio run -t upload --upload-port <detected-port>
pio device monitor -b 115200
```

macOS 常見格式是 `/dev/cu.usbmodemXXXX`，但重新插拔或進入 bootloader 後尾碼
可能改變。請永遠使用 `pio device list` 當下列出的值，不要沿用其他電腦或舊指令
中的 port。

如果 PlatformIO 顯示 port 不存在，重新插拔 USB、關閉 serial monitor，再執行
`pio device list`，用新的 port 重試。請參考[疑難排解](troubleshooting.zh-TW.md)。

## 啟動本機服務

先在 Codex 完成一次工作。把下方 IP 換成電腦的區網 IP。複製產生的權杖到裝置，之後重啟請沿用同一組。

```bash
export HOST=192.168.1.10
export AUTH_TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(24))')"
printf '%s\n' "$AUTH_TOKEN"
python3 proxy/codex_usage_proxy.py
```

## 設定裝置

1. 連線至 `ESP32-Codex-Dashboard`，初始密碼為 `dashboard1`。開啟 `http://192.168.4.1`，更換 AP 密碼。
2. 填入區網 Wi-Fi、`http://192.168.1.10:8787/usage`（替換 IP）及 Proxy 權杖，儲存並依提示重啟。
3. 開始一個 Codex 任務，觀察 Thinking 和 Working。短按上鍵查看兩個區間。長按上鍵只會重讀檔案，無法要求 Codex 產生新紀錄。

[疑難排解](troubleshooting.zh-TW.md) · [安全設定](security.zh-TW.md)
