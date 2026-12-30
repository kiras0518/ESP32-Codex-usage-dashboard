"""Read local Codex rollout metadata. Never retain messages or tool arguments."""
import json
import time
from dataclasses import dataclass, field
from datetime import datetime, timezone
from pathlib import Path
from threading import Lock

WINDOWS = {300: "fiveHour", 10080: "sevenDay"}
ACTIVE = ("thinking", "working")


def obj(value):
    return value if isinstance(value, dict) else {}


def count(value):
    return value if type(value) is int and 0 <= value <= 0xffffffff else 0


@dataclass
class Session:
    inode: int = 0
    offset: int = 0
    started: float = 0
    updated: float = 0
    measured: float = 0
    state: str = "idle"
    model: str = ""
    tokens: int = 0
    capacity: int = 0
    windows: dict = field(default_factory=dict)

    def update(self, record, now):
        stamp = record.get("timestamp")
        if not isinstance(stamp, str):
            return
        dt = datetime.fromisoformat(stamp.replace("Z", "+00:00"))
        if not dt.tzinfo or not 0 < (at := dt.timestamp()) <= now + 60:
            return
        payload = obj(record.get("payload"))
        kind = record.get("type")
        event = payload.get("type")
        if kind == "turn_context":
            model = payload.get("model")
            if isinstance(model, str) and model.isascii() and model.isprintable():
                self.model = model[:32]
            return
        if kind == "event_msg" and event == "token_count":
            self.metrics(payload, at)
            if self.state in ACTIVE:
                self.updated = max(self.updated, at)
            return
        if at < self.updated:
            return
        if kind == "event_msg" and event == "task_started":
            self.started = at
            self.state = "thinking"
        elif kind == "event_msg" and event == "task_complete":
            self.state = "done"
        elif kind == "event_msg" and event in ("turn_aborted", "error", "task_failed"):
            self.state = "error"
        elif kind == "response_item" and event in ("function_call", "custom_tool_call"):
            self.state = "working"
        elif kind == "response_item" and event in ("function_call_output", "custom_tool_call_output", "reasoning"):
            self.state = "thinking"
        else:
            return
        self.updated = at

    def metrics(self, payload, at):
        info = obj(payload.get("info"))
        tokens = count(obj(info.get("last_token_usage")).get("total_tokens"))
        if tokens and at >= self.measured:
            self.measured, self.tokens = at, tokens
            self.capacity = count(info.get("model_context_window"))
        limits = obj(payload.get("rate_limits"))
        if limits.get("limit_id") not in (None, "codex"):
            return
        for slot in ("primary", "secondary"):
            block = obj(limits.get(slot))
            minutes = count(block.get("window_minutes"))
            value = block.get("used_percent")
            reset = block.get("resets_at")
            if minutes not in WINDOWS or type(value) not in (float, int) or not 0 <= value <= 100:
                continue
            if reset is not None and (type(reset) not in (float, int) or not at < reset < 253402300799):
                continue
            if at >= self.windows.get(minutes, (0,))[0]:
                self.windows[minutes] = (at, int(value + .5), reset)


class Dashboard:
    def __init__(self, root):
        self.root = Path(root)
        self.files = {}
        self.lock = Lock()
        self.checked = 0

    def scan(self, now):
        paths = {}
        for path in self.root.rglob("rollout-*.jsonl"):
            try:
                if path.is_file() and not path.is_symlink():
                    paths[path] = path.stat()
            except OSError:
                continue
        current = {}
        for path in sorted(paths, key=lambda p: paths[p].st_mtime, reverse=True)[:32]:
            stat = paths[path]
            session = self.files.get(path)
            if not session or session.inode != stat.st_ino or stat.st_size < session.offset:
                session = Session(inode=stat.st_ino)
            try:
                if session.offset != stat.st_size:
                    with path.open("rb") as stream:
                        stream.seek(session.offset)
                        for line in stream:
                            if not line.endswith(b"\n"):
                                break  # Re-read a partially written record next time.
                            session.offset += len(line)
                            if not any(key in line for key in (b'token_count', b'turn_context',
                                       b'task_', b'turn_aborted', b'error', b'function_call',
                                       b'custom_tool_call', b'reasoning')):
                                continue
                            try:
                                session.update(obj(json.loads(line)), now)
                            except (ValueError, OverflowError, RecursionError):
                                continue
            except OSError:
                continue
            current[path] = session
        self.files = current
        self.checked = now

    def read(self, force=False, now=None):
        with self.lock:
            now = time.time() if now is None else now
            if force or now - self.checked >= 1:
                self.scan(now)
            sessions = list(self.files.values())
            live = [s for s in sessions if s.state in ACTIVE and now - s.updated < 300]
            s = max(live or sessions, key=lambda x: x.updated, default=Session())
            age = max(0, int(now - s.updated)) if s.updated else 0
            state = s.state if live or (s.state in ("done", "error") and age < 15) else "idle"
            end = now if live else s.updated
            status = dict(state=state, revision=int(s.updated * 1000) & 0xffffffff,
                          activeCount=len(live), updatedAgoSec=age, project="CODEX",
                          elapsedSec=max(0, int(end - s.started)) if s.started else 0,
                          model=s.model, metricsAvailable=bool(s.measured),
                          metricsAgeSec=max(0, int(now - s.measured)) if s.measured else 0,
                          contextTokens=s.tokens, contextWindow=s.capacity,
                          contextPct=min(100, round(100*s.tokens/s.capacity)) if s.capacity else 0,
                          tool="Tool" if state == "working" else "", target="",
                          message="Codex stopped" if state == "error" else "")
            usage = dict(valid=True, stale=False, model=s.model,
                         activity="running" if live else "idle", nextRefreshSec=1)
            for minutes, name in WINDOWS.items():
                usage[name] = dict(available=False, utilization=0, resetsAt="")
                latest = max((x.windows[minutes] for x in sessions if minutes in x.windows),
                             key=lambda row: row[0], default=None)
                if not latest:
                    continue
                at, value, reset = latest
                if now >= (reset or at + minutes*60):
                    continue
                iso = datetime.fromtimestamp(reset, timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ") if reset else ""
                age = max(0, int(now - at))
                usage[name] = dict(available=True, utilization=value, resetsAt=iso,
                                   source="codex", observedAt=at, dataAgeSec=age, stale=age > 300)
                usage["stale"] |= age > 300
            return usage, status
