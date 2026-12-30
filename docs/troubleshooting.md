# Troubleshooting

| Symptom | Check |
| --- | --- |
| No upload port | Use a USB data cable, close serial monitors and repeat `pio device list`. |
| Setup page unavailable | Join `ESP32-Codex-Dashboard` and open `http://192.168.4.1`. Reconfigure after migrating to the new settings namespace. |
| Offline | Check [the API](../proxy/README.md) from the host. Verify HOST is the LAN address, the board can reach the port and the URL ends in `/usage`. |
| HTTP 401 | Enter the same dedicated token on the device and host, without the Bearer prefix in the portal. |
| Both windows show -- | Check CODEX_HOME, permissions and the session count at startup. Run a Codex task. Some sessions have no supported rate-limit snapshots. |
| STALE | Compare each window’s dataAgeSec with the device’s last fetch time. Holding the top button rescans existing files only. |
| Unexpected activity | Multiple sessions can run at once. The most recently updated active session wins. After five quiet minutes an unfinished task is treated as idle. |
