"""Read-only Codex dashboard bridge. Python 3.9+, standard library only."""
import hmac
import json
import os
import re
import threading
import time
import urllib.request
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HOME = Path(os.getenv("CODEX_HOME") or Path.home() / ".codex")
URL = "https://chatgpt.com/backend-api/wham/usage"
lock = threading.Lock()
cache = {}
binding = None
retry = 0


def windows(data, now):
    result = {}
    for key in ("primary_window", "secondary_window"):
        window = data["rate_limit"].get(key) or {}
        name = {18000: "fiveHour", 604800: "sevenDay"}.get(window.get("limit_window_seconds"))
        used, reset = window.get("used_percent"), window.get("reset_at")
        if (name and type(used) in (float, int) and 0 <= used <= 100
                and type(reset) is int and now < reset <= now + 604860):
            result[name] = dict(available=True, utilization=round(used),
                                resetsAt=time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(reset)))
    return result


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def usage(force=False):
    global binding, cache, retry
    with lock:
        now = time.time()
        try:
            tokens = json.loads((HOME / "auth.json").read_text())["tokens"]
            token = tokens["access_token"]
            account = tokens.get("account_id")
            if not token:
                raise ValueError
        except (OSError, ValueError, TypeError, KeyError):
            cache, binding, retry = {}, None, 0
            return dict(valid=False, error="Login required")
        if binding != (account, token):
            cache, binding, retry = {}, (account, token), 0
        stale = False
        if now >= retry or (force and not cache.get("_failed") and retry-now <= 55):
            headers = {"Authorization": "Bearer " + token, "Accept": "application/json"}
            if account:
                headers["ChatGPT-Account-Id"] = account
            request = urllib.request.Request(URL, headers=headers)
            try:
                with urllib.request.build_opener(NoRedirect).open(request, timeout=6) as response:
                    data = json.load(response)
                if not windows(data, now):
                    raise ValueError
                cache, retry = data, now + 60
            except (OSError, ValueError, TypeError, KeyError, AttributeError) as exc:
                if getattr(exc, "code", None) in (401, 403):
                    cache = {}
                retry = now + 30
                stale = True
        else:
            stale = cache.get("_failed", False)
        cache["_failed"] = stale
        blocks = windows(cache, now) if "rate_limit" in cache else {}
        return dict(valid=bool(blocks), stale=stale, nextRefreshSec=max(1, int(retry-now)),
                    **blocks)


def activity(lines, now):
    state, model, stamp, start, count, size = "idle", "", 0, 0, 0, 0
    for line in lines:
        try:
            event = json.loads(line)
            p = event["payload"]
            kind = event["type"]
            ts = datetime.fromisoformat(event["timestamp"].replace("Z", "+00:00")).timestamp()
            if kind == "turn_context" and re.fullmatch(r"[a-zA-Z0-9._-]{1,36}", p.get("model", "")):
                model = p["model"]
            if kind != "event_msg":
                continue
            action = p["type"]
            if action == "task_started":
                state, start, count, size = "thinking", ts, 0, 0
            elif action in ("task_complete", "turn_aborted"):
                state = "done" if action == "task_complete" else "error"
            elif action in ("token_count", "agent_message", "exec_command_end"):
                if state not in ("done", "error"):
                    state = "working"
                if action == "token_count" and p.get("info"):
                    info = p["info"]
                    count = int(info["last_token_usage"]["total_tokens"])
                    size = int(info.get("model_context_window") or 0)
            else:
                continue
            stamp = ts
        except (ValueError, TypeError, KeyError, AttributeError, OverflowError):
            continue
    age = max(0, int(now-stamp))
    if age > (30 if state in ("done", "error") else 180):
        state = "idle"
    return dict(project="CODEX", state=state, model=model, revision=int(stamp),
                elapsedSec=max(0, int(now-start)) if start else 0, updatedAgoSec=age,
                metricsAvailable=size > 0, contextTokens=count, contextWindow=size,
                contextPct=min(100, round(100*count/size)) if size else 0,
                metricsAgeSec=age, activeCount=int(state in ("working", "thinking")))


def status():
    try:
        root = HOME / "sessions"
        days = sorted(root.glob("????/??/??"), reverse=True)[:2]
        paths = sorted((p for day in days for p in day.glob("rollout-*.jsonl")),
                       key=lambda p: p.stat().st_mtime, reverse=True)
        for path in paths[:12]:
            with path.open("rb") as stream:
                stream.seek(max(0, path.stat().st_size - 1024*1024))
                snapshot = activity(stream, time.time())
            if snapshot["model"] != "codex-auto-review" and snapshot["revision"]:
                return snapshot
    except (ValueError, OSError):
        pass
    return dict(project="CODEX", state="idle")


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if not hmac.compare_digest(self.headers.get("Authorization", "").encode(), secret):
            return self.send_error(401)
        endpoint = {"/usage": usage, "/status": status}.get(self.path.partition("?")[0])
        if not endpoint:
            return self.send_error(404)
        payload = usage(self.path == "/usage?force=1") if endpoint is usage else status()
        body = json.dumps(payload).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)


if __name__ == "__main__":
    password = os.environ.get("DASHBOARD_TOKEN", "")
    if len(password) < 16:
        raise SystemExit("Set DASHBOARD_TOKEN (16+ characters)")
    secret = ("Bearer " + password).encode()
    ThreadingHTTPServer((os.getenv("HOST", "127.0.0.1"), int(os.getenv("PORT", "8787"))), Handler).serve_forever()
