# First setup on macOS

[繁體中文](installation.zh-TW.md) · [Troubleshooting](troubleshooting.md)

Use a LILYGO T-Display S3 (320 × 170), USB-C data cable, Mac, phone and trusted 2.4 GHz Wi-Fi. A Mac on 5 GHz works on the same LAN if clients can reach each other. Skip to step 3 for a flashed board or steps 4 and 6 for a running installation.

## 1. Prepare the Mac

Download the project with `git clone https://github.com/kiras0518/ESP32-Codex-usage-dashboard.git`, then open its folder with `cd ESP32-Codex-usage-dashboard`. Run a short Codex task on this Mac so the proxy has a session to read. Check `python3 --version`: 3.10 or newer is recommended, and the 3.9 bundled with Apple's developer tools also works. If Python is missing or older, [install it](https://www.python.org/downloads/macos/), then open a new Terminal window and return to the project folder. Connect the board and run these commands in order.

```sh
python3 -m venv "$HOME/.venvs/esp32-codex"
"$HOME/.venvs/esp32-codex/bin/python" -m pip install platformio
"$HOME/.venvs/esp32-codex/bin/pio" device list
```

## 2. Flash the board

Repeat the last command with the board disconnected and connected. Replace the example port below with the new port. Check the board model and close any serial monitor. Uploading replaces existing firmware.

```sh
PIO="$HOME/.venvs/esp32-codex/bin/pio"
"$PIO" run && "$PIO" run -t upload --upload-port /dev/cu.usbmodem101
```

The first build downloads dependencies. Wait for the upload to report `SUCCESS`. Leave the board powered. If the upload fails, [enter download mode manually](troubleshooting.md#enter-download-mode-manually) and try again.

## 3. Start the proxy

In the project folder run `lsof -nP -iTCP:8787 -sTCP:LISTEN` to see whether the port is in use. If it prints nothing, paste the entire block below.

If it prints a line, note the number under `PID` and run `ps -o args= -p 12345` with that number in place of 12345. The file name at the end tells you what to do:

| Program shown | Next step |
|---|---|
| `codex_usage_proxy.py` | The Codex proxy is already running. Skip to step 4 |
| `claude_usage_proxy.py` | This is the old Claude proxy. [Stop it](troubleshooting.md#stop-the-old-claude-proxy), then paste the block below |
| Anything else | Leave it running and switch ports as described under Address already in use in [Troubleshooting](troubleshooting.md) |

Check the Wi-Fi device with `networksetup -listallhardwareports` and replace `en0` in both steps 3 and 4 if needed.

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

Keep the printed URL and key private. Allow incoming LAN connections for Python if prompted. Leave this window open. Control+C stops the server. After a reboot repeat this step in the project folder to reuse the key.

## 4. Verify the proxy

In another Terminal window run the following. It assumes the key file and port from step 3.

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

Expect `usage 200` with `'available': True` for at least one window, and `status 200`. If both windows are unavailable, run a Codex task and try again. `'stale': True` means Codex has recorded nothing for five minutes. Idle is normal between tasks. Resolve errors before continuing.

## 5. Set up Wi-Fi on your phone

Leave the Mac on the LAN. **Send the Proxy URL and Pairing key from step 3 to your phone first**, because the phone may have no internet access on the board's hotspot. On an iPhone, copy them with Universal Clipboard and paste them into Notes, or AirDrop a text file. On Android, transfer a text file over USB. The key is 48 characters long and hidden as you enter it, so paste it instead of typing.

Join `ESP32-Codex-Dashboard` on your phone with the initial password `dashboard1`. Stay connected even without internet. Open [http://192.168.4.1](http://192.168.4.1) while on that hotspot. The portal is in Traditional Chinese.

Under 連接 Wi-Fi enter your home or office 2.4 GHz network name and password. Then fill in **Codex Proxy 與熱點設定**, which opens by itself until a proxy URL is saved.

| Field | Value |
|---|---|
| 代理網址 | Full printed URL including the Mac IP and `/usage`, e.g. `http://192.168.1.20:8787/usage` |
| 配對金鑰 | Printed key without a Bearer prefix. Leave blank to keep an existing key. Never enter OpenAI credentials |
| 用量更新間隔（秒） | Default 30, range 5–3600 |
| 設定熱點密碼 | Choose a new 8–32 character alphanumeric hotspot password |

Tap 儲存設定 to save, then 重新啟動 to restart if shown. Switch your phone back to normal Wi-Fi. The board pauses its network search for up to a minute after someone uses the settings page. Use the new hotspot password for later changes. Once the board receives data, delete the copy of the key from your phone.

## 6. Verify the display

Wait one interval. Tap the upper button and compare **used** percentages on the LCD with `utilization` in step 4. An unavailable window does not mean zero. Tap again and run a Codex task. Look for Working or Done.

If the screen shows Offline, the board cannot reach the proxy: see [Troubleshooting](troubleshooting.md). If the Mac IP changes, restart the proxy and update the board URL.

On Linux, use the [sample user service](../proxy/README.md) instead of step 3.

[Controls and screens](device-reference.md) · [Security](security.md)
