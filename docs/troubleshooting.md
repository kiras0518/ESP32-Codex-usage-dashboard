# Codex troubleshooting

[Setup](installation.md) · [繁體中文](troubleshooting.zh-TW.md)

| Symptom | Check |
|---|---|
| Missing or busy port | Use a data cable, reconnect directly, repeat device list and close serial monitors |
| Cannot join | Forget `ESP32-Codex-Dashboard` and rejoin with your updated password or the initial `dashboard1` |
| No internet | Stay on the hotspot and type `http://192.168.4.1`. Temporarily disable cellular data if the phone switches away |
| Check Wi-Fi IP | Verify the Wi-Fi interface name in step 3 |
| Address already in use | Identify the listener with step 3. Reuse your running proxy, stop an old Claude proxy, or change 8787 consistently in steps 3–5 |
| Connection refused | Check the proxy process, Mac IP and sleep state |
| HTTP 401 | Verify the pairing key with step 4. A plain browser request lacks the required header |
| Mac works but board offline | Use the LAN IP and /usage, check 2.4 GHz credentials, firewall and guest isolation, then save and restart. Close the settings page and wait a minute: the board pauses its network search while the page is in use |
| Both windows show -- | Check CODEX_HOME, permissions and the session count at startup. Run a Codex task. Some sessions have no supported rate-limit snapshots. |
| STALE | Compare each window’s dataAgeSec with the device’s last fetch time. Holding the top button rescans existing files only. |
| Unexpected activity | Multiple sessions can run at once. The most recently updated active session wins. After five quiet minutes an unfinished task is treated as idle. |

A factory reset clears Wi-Fi and pairing settings. Keep your URL and key before resetting.
