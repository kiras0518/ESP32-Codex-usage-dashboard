# Codex session proxy

Run on the same computer and under the same user as Codex. Follow the [setup guide](../docs/installation.md) for the device and token.

| Environment | Default | Purpose |
| --- | --- | --- |
| `CODEX_HOME` | `~/.codex` | Parent of the sessions directory |
| `HOST` | `127.0.0.1` | Bind address. Set the host’s LAN IP for the ESP32. |
| `PORT` | `8787` | HTTP port |
| `AUTH_TOKEN` | Required | Dedicated bearer token, up to 95 printable ASCII characters |

## Verify locally

Run these in another shell with the same environment variables as the proxy.

```sh
base="http://${HOST:-127.0.0.1}:${PORT:-8787}"
curl -fsS "$base/health"
curl -fsS -H "Authorization: Bearer $AUTH_TOKEN" "$base/usage"
curl -fsS -H "Authorization: Bearer $AUTH_TOKEN" "$base/status"
```

| GET endpoint | Result |
| --- | --- |
| `/health` | Public liveness check. A healthy process can have no sessions. |
| `/usage` | Authenticated. Each of `fiveHour` and `sevenDay` has `available`, `utilization` and UTC `resetsAt`. Available windows include Unix `observedAt`, `dataAgeSec` and `stale`. |
| `/usage?force=1` | Bypass the one-second scan interval. Reads only local files. |
| `/status` | Authenticated. State, revision, elapsed seconds, active count, model and token metrics. Tool activity uses a generic label. |

## How to interpret the readings

The proxy incrementally reads the 32 most recently modified `sessions/**/rollout-*.jsonl` files. On restart it rereads those files. Use a dedicated session directory per account. The local record format can change across Codex versions.

- The latest valid `token_count.rate_limits` observation wins independently per window. The proxy accepts 300 and 10080 minutes from either slot when the limit ID is `codex` or unspecified. Percentages round to the nearest integer. Missing values preserve earlier observations. Zero is valid.
- After five minutes without updates the reading becomes stale. It expires at reset or, if unknown, after one window length. `valid: true` means the response is usable. Check each window’s `available` before displaying it.
- Task starts and tool results indicate thinking. Tool calls indicate working. Completion or failure is reported for 15 seconds. Active sessions take precedence and time out after five minutes of inactivity.
- `contextTokens` is the latest recorded nonzero `last_token_usage.total_tokens`, an estimate of recent request size. It does not measure account quota or exact context occupancy.

For Linux, install [the sample user service](codex-usage-proxy.service) under `~/.config/systemd/user/`. Adjust the checkout path and create a private `~/.config/codex-dashboard.env` with HOST and AUTH_TOKEN lines. Run `systemctl --user daemon-reload` followed by `systemctl --user enable --now codex-usage-proxy`.
