# ESP32 Codex Usage Dashboard

English | [繁體中文](README.zh-TW.md)

See five-hour and seven-day Codex usage, reset countdowns, model and task activity on the 320×170 LCD of a LILYGO T-Display S3.

```text
Local Codex sessions (.jsonl) → Python proxy → Wi-Fi → ESP32-S3
```

The proxy reads the 32 most recently modified session files. Percentages come from recorded quota snapshots and do not measure API billing. Missing windows display as `--`. Accounts sharing a session directory can produce mixed readings. Use separate `CODEX_HOME` directories.

## Quick start

1. Start the Python 3.10+ proxy on the Codex host with a dedicated bearer token.
2. Flash the LILYGO T-Display S3 with PlatformIO.
3. Join `ESP32-Codex-Dashboard` and open `http://192.168.4.1` to set Wi-Fi, proxy URL and token. This firmware uses a separate settings namespace, so configure it again after upgrading.

[Installation](docs/installation.md) · [Device controls](docs/device-reference.md) · [Proxy API](proxy/README.md) · [Troubleshooting](docs/troubleshooting.md) · [Privacy and security](docs/security.md)

## Reading the display

Midnight Aurora pairs an indigo background with an animated pixel-art mascot: it stands by when idle, thinks, runs while tools work, jumps when a task is done, and dozes off in sleep. The frames come from a Codex pet spritesheet; to use another one, replace `assets/mascot/spritesheet.webp`, run `python3 scripts/build_mascot.py` (needs Pillow) and flash again. The Usage screen shows reset and update times in Taipei time (UTC+8). Open the [layout preview](docs/layout-preview.html) locally in a browser.

| Used | Color |
| --- | --- |
| 0–30% | Mint |
| 31–60% | Ice blue |
| 61–80% | Gold |
| 81–100% | Rose |

## Build and test

```bash
pio run
python3 -m unittest discover -s scripts
python3 -m unittest discover -s proxy
```

[MIT](LICENSE)
