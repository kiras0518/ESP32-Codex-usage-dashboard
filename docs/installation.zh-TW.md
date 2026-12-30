# 第一次設定 Codex 顯示器（macOS）

[首頁](../README.zh-TW.md) · [English](installation.md) · [故障排除](troubleshooting.zh-TW.md)

準備 Mac、手機、LILYGO T-Display S3（320 × 170）、可傳輸資料的 USB-C 線，以及允許裝置互相連線的 2.4 GHz Wi-Fi。Mac 可使用同區網的 5 GHz。避免使用會隔離裝置的訪客網路。

**已燒錄可跳到第 3 步。** 已配對且代理仍在執行，直接做第 4、6 步。燒錄會取代原韌體，請先確認板型。

## 1. 準備 Mac 和專案

1. 開啟「終端機」，執行 `git clone https://github.com/kiras0518/ESP32-Codex-usage-dashboard.git` 下載專案。
2. 執行 `cd ESP32-Codex-usage-dashboard` 進入專案資料夾。
3. 在這台 Mac 用 Codex 執行一個簡短任務，讓代理有紀錄可讀。執行 `python3 --version` 查看版本，建議 3.10 以上，Apple 開發工具附的 3.9 也能使用。缺少或版本更舊時，請先[安裝 Python](https://www.python.org/downloads/macos/)，再開新的終端機視窗並回到專案資料夾。
4. 插上板子，逐行執行下列指令。工具會裝在獨立環境中。

```sh
python3 -m venv "$HOME/.venvs/esp32-codex"
"$HOME/.venvs/esp32-codex/bin/python" -m pip install platformio
"$HOME/.venvs/esp32-codex/bin/pio" device list
```

## 2. 找到板子並燒錄

拔插板子前後各執行一次上方最後一行，找出新增的 `/dev/cu.usbmodem…`。關閉序列監控，**把下方範例埠換成你的實際埠**。

```sh
PIO="$HOME/.venvs/esp32-codex/bin/pio"
"$PIO" run && "$PIO" run -t upload --upload-port /dev/cu.usbmodem101
```

第一次建置會下載套件。等燒錄也顯示 `SUCCESS`，板子會自動重啟。請保持供電，此時畫面尚無用量是正常的。若上傳失敗，請[手動進入燒錄模式](troubleshooting.zh-TW.md#手動進入燒錄模式)再試一次。

## 3. 在 Mac 啟動代理

在專案目錄執行 `lsof -nP -iTCP:8787 -sTCP:LISTEN`，檢查連接埠是否已被使用。沒有輸出就直接貼上下方整段。

若有輸出，記下 `PID` 欄的數字，執行 `ps -o args= -p 12345`（把 12345 換成該數字），再依結尾的檔名處理：

| 顯示的程式 | 下一步 |
|---|---|
| `codex_usage_proxy.py` | Codex 代理已在執行，跳到第 4 步 |
| `claude_usage_proxy.py` | 這是舊的 Claude 代理，先[停掉它](troubleshooting.zh-TW.md#停掉舊的-claude-代理)，再貼上下方整段 |
| 其他程式 | 不要停掉它，依[故障排除](troubleshooting.zh-TW.md)的 Address already in use 改用其他埠 |

範例假設 Wi-Fi 是 `en0`。用 `networksetup -listallhardwareports` 查看 Wi-Fi 下的 Device，必要時一起替換第 3、4 步的 `en0`。

```sh
start_codex_display() {
  local dir="$HOME/Library/Application Support/ESP32Codex"
  local host="$(ipconfig getifaddr en0)"
  [ -n "$host" ] || { echo "Check Wi-Fi IP"; return 1; }
  mkdir -p -m 700 "$dir" || return 1
  if [ ! -e "$dir/token" ]; then
    (umask 077 && openssl rand -hex 24 > "$dir/token") || return 1
  fi
  local key="$(cat "$dir/token")"
  printf 'Proxy URL  http://%s:8787/usage\nPairing key  %s\n' "$host" "$key"
  AUTH_TOKEN="$key" HOST="$host" PORT=8787 python3 proxy/codex_usage_proxy.py
}
start_codex_display
```

記下 **Proxy URL** 和 **Pairing key**。請勿分享終端機截圖。若 macOS 詢問，允許 Python 接收區網連線。保持視窗開啟，按 Control+C 會停止代理。重開機後回到專案目錄重跑這段即可，金鑰會沿用。若出現錯誤，先看[故障排除](troubleshooting.zh-TW.md)。

## 4. 先驗證 Mac 端

另開終端機視窗貼上整段，任何目錄都能執行。若已用其他方法啟動代理，請先確認使用相同的金鑰檔和連接埠。

```sh
python3 - <<'PY'
import json, pathlib, subprocess, urllib.request
host = subprocess.check_output(["ipconfig", "getifaddr", "en0"], text=True).strip()
key = (pathlib.Path.home() / "Library/Application Support/ESP32Codex/token").read_text().strip()
for path in ("usage", "status"):
    req = urllib.request.Request(f"http://{host}:8787/{path}", headers={"Authorization": "Bearer " + key})
    with urllib.request.urlopen(req, timeout=12) as response:
        print(path, response.status, json.load(response))
PY
```

確認 `usage 200`，且至少有一個額度視窗為 `'available': True`。若兩個都是 `False`，先執行一次 Codex 任務再試。`'stale': True` 表示 Codex 已超過五分鐘沒有新紀錄。`status 200` 表示狀態端點可讀，沒執行任務時可為 `idle`。若失敗，先排除代理問題再配網。

## 5. 用手機配網

**Mac 保持連接原本的網路。** 以下三組密碼用途不同。

1. **先把第 3 步的 Proxy URL 和 Pairing key 傳到手機。** 連上板子熱點後，手機可能無法上網。iPhone 可用共用剪貼簿複製後貼到備忘錄，或用 AirDrop 傳文字檔。Android 可用 USB 傳文字檔。金鑰有 48 個字元，而且輸入時會被遮住，請用貼上，不要手打。
2. 手機加入 `ESP32-Codex-Dashboard`，初始密碼為 `dashboard1`。若提示沒有網際網路，選擇保持連線。
3. 瀏覽器開啟 [http://192.168.4.1](http://192.168.4.1)。只有連上板子熱點時才能開啟。
4. 在「連接 Wi-Fi」填入**家中或辦公室**的 2.4 GHz 網路名稱和密碼。請勿填入板子的熱點名稱。
5. 依表格填寫「Codex Proxy 與熱點設定」。尚未儲存過代理網址時，這一區會自動展開。

| 欄位 | 填入內容 |
|---|---|
| 代理網址 | 第 3 步的完整網址，例如 `http://192.168.1.20:8787/usage`。請使用 Mac 的實際 IP，保留 `/usage` |
| 配對金鑰 | 第 3 步的 Pairing key，不加 `Bearer`。已配對且金鑰未變可留空。請勿貼上 OpenAI 憑證 |
| 用量更新間隔（秒） | 預設 `30`，可填 5 到 3600 |
| 設定熱點密碼 | 換成自己記得的 8 到 32 個英數字元，下次連熱點要用新密碼 |

6. 按「儲存設定」。若出現「重新啟動」，按下並確認。手機會暫時斷線，請切回平常的 Wi-Fi。有人使用設定頁後，板子最多會暫停搜尋網路一分鐘。
7. 確認板子能收到資料後，刪除手機上的金鑰副本。

## 6. 確認板子真的收到資料

- 等一個更新週期，短按上鍵切到用量頁。比對 LCD 和第 4 步 `fiveHour`、`sevenDay` 的 `utilization`。這是已用百分比，沒有提供的視窗不能當成 0%。
- 短按上鍵回主畫面，在 Mac 執行 Codex 任務，觀察 Working 或 Done。短任務可能略過 Thinking。
- 若畫面顯示 Offline，表示板子連不到代理，請看[故障排除](troubleshooting.zh-TW.md)。

日後若 Mac 的 IP 改變，請重啟代理，回第 5 步更新網址。[按鍵與畫面說明](device-reference.zh-TW.md) · [安全設定](security.zh-TW.md)

Linux 可改用[使用者服務範例](../proxy/README.md)取代第 3 步。
