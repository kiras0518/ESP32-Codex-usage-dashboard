"""Read-only HTTP adapter for the ESP32 Codex display."""
import hmac
import json
import os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit, parse_qs

from codex_sessions import Dashboard


class Handler(BaseHTTPRequestHandler):
    server_version = "CodexDashboard/1.0"

    def log_message(self, *args):
        pass  # Never log query strings.

    def reply(self, code, data):
        body = json.dumps(data, separators=(",", ":")).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path == "/health":
            return self.reply(200, {"ok": True})
        auth = self.headers.get("Authorization", "").encode()
        if not hmac.compare_digest(auth, self.server.authorization):
            return self.reply(401, {"error": "Unauthorized"})
        if url.path not in ("/usage", "/status"):
            return self.reply(404, {"error": "Unknown endpoint"})
        force = url.path == "/usage" and parse_qs(url.query).get("force") == ["1"]
        usage, status = self.server.dashboard.read(force=force)
        self.reply(200, usage if url.path == "/usage" else status)


def server(address, root, token):
    if not token or not token.isascii() or not token.isprintable() or len(token) > 95 or token.strip() != token:
        raise ValueError("Set AUTH_TOKEN to 1–95 printable ASCII characters")
    http = ThreadingHTTPServer(address, Handler)
    http.dashboard = Dashboard(root)
    http.authorization = ("Bearer " + token).encode()
    return http


if __name__ == "__main__":
    root = Path(os.getenv("CODEX_HOME", "~/.codex")).expanduser() / "sessions"
    address = (os.getenv("HOST", "127.0.0.1"), int(os.getenv("PORT", "8787")))
    with server(address, root, os.getenv("AUTH_TOKEN")) as http:
        http.dashboard.read()
        print(f"Codex dashboard on {address[0]}:{address[1]} ({len(http.dashboard.files)} sessions)", flush=True)
        http.serve_forever()
