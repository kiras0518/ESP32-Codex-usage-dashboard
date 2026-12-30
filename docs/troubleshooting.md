# Codex troubleshooting

[Setup](installation.md) · [繁體中文](troubleshooting.zh-TW.md)

| Symptom | Check |
|---|---|
| Missing or busy port | Use a data cable, reconnect directly, repeat device list and close serial monitors |
| Port found but upload fails | Close serial monitors and retry. If it still fails, [enter download mode manually](#enter-download-mode-manually) |
| Cannot join | Forget `ESP32-Codex-Dashboard` and rejoin with your updated password or the initial `dashboard1` |
| No internet | Stay on the hotspot and type `http://192.168.4.1`. Temporarily disable cellular data if the phone switches away |
| Check Wi-Fi IP | Verify the Wi-Fi interface name in step 3 |
| Address already in use | Identify the program with `lsof` and `ps` as in step 3. Reuse a running Codex proxy, [stop an old Claude proxy](#stop-the-old-claude-proxy), or for any other service change 8787 consistently in steps 3–5 |
| Connection refused | Check the proxy process, Mac IP and sleep state |
| HTTP 401 | Verify the pairing key with step 4. A plain browser request lacks the required header. If needed, send the same key to your phone and paste it into the portal again |
| Mac works but board offline | Use the LAN IP and /usage, check 2.4 GHz credentials, firewall and guest isolation, then save and restart. Close the settings page and wait a minute: the board pauses its network search while the page is in use |
| Both windows show -- | Check CODEX_HOME, permissions and the session count at startup. Run a Codex task. Some sessions have no supported rate-limit snapshots. |
| STALE | Compare each window’s dataAgeSec with the device’s last fetch time. Holding the top button rescans existing files only. |
| Unexpected activity | Multiple sessions can run at once. The most recently updated active session wins. After five quiet minutes an unfinished task is treated as idle. |

## Enter download mode manually

1. Keep USB connected and hold **BOOT**.
2. Press and release **RST**, then release **BOOT**.
3. Repeat the last command of step 1. The port name may have changed, so upload again with the new one.
4. After `SUCCESS`, press **RST** if the board does not restart by itself.

## Stop the old Claude proxy

Boards still running the Claude firmware stop receiving data once it is off. First check whether macOS starts it in the background:

```sh
launchctl list | grep claude-usage-proxy
```

**If it prints a line:** the last column is the service name. Put your name in the first line below, then run the lines in order. `kill` alone may not be enough, because macOS can restart the service.

```sh
LABEL="com.example.claude-usage-proxy"
launchctl bootout "gui/$(id -u)/$LABEL"
launchctl disable "gui/$(id -u)/$LABEL"
```

To restore automatic startup later, run `launchctl enable "gui/$(id -u)/$LABEL"` and log in to the Mac again.

**If it prints nothing:** press Control+C in the Terminal window running it. If you cannot find that window, run `kill 12345` with the PID from step 3 in place of 12345.

Finally, repeat `lsof` from step 3 and continue only when it prints nothing.

## Reset settings

A factory reset clears Wi-Fi and pairing settings. Keep your URL and key before resetting.
