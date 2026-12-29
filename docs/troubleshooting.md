# Codex troubleshooting

[Setup](installation.md) · [繁體中文](troubleshooting.zh-TW.md)

| Symptom | Check |
|---|---|
| Missing or busy port | Use a data cable, reconnect directly, repeat device list and close serial monitors |
| Cannot join | Forget `ESP32-Codex-Dashboard` and rejoin with your updated password or the initial `dashboard1` |
| No internet | Stay on the hotspot and type `http://192.168.4.1`. Temporarily disable cellular data if the phone switches away |
| Check Wi-Fi IP | Verify the Wi-Fi interface name in step 3 |
| Address already in use | Identify the listener with step 3. Reuse your running proxy or change 8788 consistently in steps 3–5 |
| Connection refused | Check the proxy process, Mac IP and sleep state |
| HTTP 401 | Verify the pairing key with step 4. A plain browser request lacks the required header |
| HTTP 200 but valid is false | Sign in again on the Mac, check CODEX_HOME and retry after 30 seconds |
| STALE | Last known value. Check the Mac internet connection and login before the next refresh |
| Mac works but board offline | Use the LAN IP and /usage, check 2.4 GHz credentials, firewall and guest isolation, then save and restart |
| Always idle | Open the main screen and run a task locally on the proxy Mac. Other devices can affect usage without producing local activity |

A factory reset clears Wi-Fi and pairing settings. Keep your URL and key before resetting.
