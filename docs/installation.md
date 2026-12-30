# Install the ESP32 Codex dashboard

Use a LILYGO T-Display S3, USB-C data cable, PlatformIO, Python 3.10+ and a shared private network. Run these commands on your Codex host.

```bash
git clone https://github.com/kiras0518/ESP32-Codex-usage-dashboard.git
cd ESP32-Codex-usage-dashboard
pio run
```

The first build downloads the ESP32 toolchain and libraries declared in
`platformio.ini`.

## Find the upload port and flash

Keep the board connected and list ports before uploading:

```bash
pio device list
pio run -t upload --upload-port <detected-port>
pio device monitor -b 115200
```

On macOS the port often looks like `/dev/cu.usbmodemXXXX`, but the suffix can
change after reconnecting or entering bootloader mode. Always use the current
value from `pio device list`; do not copy a port from another machine or an old
terminal command.

If PlatformIO says that the port does not exist, reconnect the USB cable, close
serial monitors, check that the board appears in `pio device list`, and rerun the
upload with the new port. See [Troubleshooting](troubleshooting.md).

## Start the proxy

Run a Codex task first. Replace the example IP with the computer’s LAN address. Copy the generated token to the board and reuse it on subsequent starts.

```bash
export HOST=192.168.1.10
export AUTH_TOKEN="$(python3 -c 'import secrets; print(secrets.token_hex(24))')"
printf '%s\n' "$AUTH_TOKEN"
python3 proxy/codex_usage_proxy.py
```

## Configure the board

1. Join `ESP32-Codex-Dashboard` with initial password `dashboard1`. Open `http://192.168.4.1` and change the AP password.
2. Set the LAN Wi-Fi, `http://192.168.1.10:8787/usage` (replace the IP) and proxy token. Save and restart if prompted.
3. Run a Codex task to see Thinking and Working. Tap the top button for both windows. Holding it rescans files without asking Codex to write new events.

[Troubleshooting](troubleshooting.md) · [Security](security.md)
