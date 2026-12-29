# Codex Proxy

[繁體中文啟動與驗證](../docs/installation.zh-TW.md) · [English setup](../docs/installation.md)

Run `python3 proxy/codex_proxy.py` from the project root with Python 3.9+ and the environment below. The setup guides generate and reuse a private key outside the repository. Keep the computer awake. The foreground command stops when its terminal closes.

| Variable | Meaning |
|---|---|
| DASHBOARD_TOKEN | Required pairing secret, at least 16 characters. Use the guide's 48-character hex key |
| HOST | Bind address. Default 127.0.0.1 only accepts local requests. Use the Mac LAN address for the board |
| PORT | Default 8787. Both setup guides explicitly select 8788 to avoid an existing Claude proxy |
| CODEX_HOME | Optional Codex directory containing auth.json and sessions. Defaults to ~/.codex |

Both GET endpoints require `Authorization: Bearer <pairing-key>`. Use only on a trusted LAN. The server uses plain HTTP. Never send the Codex account token to the board.

- `/usage` reads ChatGPT quota windows, caches successful results for 60 seconds and backs off 30 seconds on failure. Inspect valid and stale even for HTTP 200. Sign in again if authorization expires. The proxy does not renew credentials.
- `/status` estimates activity from the latest eligible local session. It checks up to 12 recent files in the two newest date directories and reads up to the final 1 MiB per file. It skips the codex-auto-review model when identified.

The Claude service and hooks in this repository are separate legacy tools. Do not install them for Codex.
