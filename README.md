# ESP32 Codex usage display

**[繁體中文初次安裝](docs/installation.zh-TW.md)** · [English setup](docs/installation.md) · [Troubleshooting](docs/troubleshooting.md)

Display 5-hour and 7-day **used** quota, reset times and recent Codex activity on a LILYGO T-Display S3. A Python proxy on your Mac uses your Codex login and reads local task events. Keep the Mac awake and the proxy running.

- **New board** — [Install the tools and flash the firmware](docs/installation.md).
- **Already flashed** — Start at step 3. Use your phone for setup and leave your Mac on the LAN.
- **Already paired** — Reuse the saved key in step 3 after a reboot. If the proxy is running, go to steps 4 and 6.

Use a trusted LAN only. HTTP exposes the pairing key to anyone who can intercept traffic. Change the setup hotspot password and avoid public port forwarding.

[Device controls](docs/device-reference.md) · [Proxy reference](proxy/README.md) · [MIT](LICENSE)
