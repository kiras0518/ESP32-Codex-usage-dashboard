import json
import tempfile
import threading
import unittest
from datetime import datetime, timezone
from http.client import HTTPConnection
from pathlib import Path

from codex_sessions import Dashboard
from codex_usage_proxy import server

NOW = 1800000000


class DashboardTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.path = self.root / "rollout-a.jsonl"
        self.dashboard = Dashboard(self.root)

    def push(self, event, kind="event_msg", at=NOW, **extra):
        stamp = datetime.fromtimestamp(at, timezone.utc).isoformat()
        with self.path.open("a") as stream:
            print(json.dumps(dict(timestamp=stamp, type=kind, payload=dict(type=event, **extra))), file=stream)

    def read(self, seconds=0):
        return self.dashboard.read(True, NOW + seconds)

    def test_windows(self):
        self.push("token_count", rate_limits=dict(
            secondary=dict(window_minutes=300, used_percent=43.6, resets_at=NOW+10),
            primary=dict(window_minutes=10080, used_percent=0)))
        self.push("token_count", rate_limits=None)
        self.push("token_count", rate_limits=dict(limit_id="other", primary=dict(window_minutes=300, used_percent=1)))
        u, _ = self.read()
        self.assertEqual(44, u["fiveHour"]["utilization"])
        self.assertTrue(u["sevenDay"]["available"])
        self.assertEqual(0, u["sevenDay"]["utilization"])
        self.assertFalse(self.read(10)[0]["fiveHour"]["available"])
        self.assertTrue(self.read(301)[0]["stale"])

    def test_missing_and_invalid(self):
        self.assertFalse(self.read()[0]["fiveHour"]["available"])
        self.path.write_text('bad json\n')
        for value in (-1, None, True, 101, "12"):
            self.push("token_count", rate_limits=dict(primary=dict(window_minutes=300, used_percent=value)))
        self.assertFalse(self.read()[0]["fiveHour"]["available"])

    def test_incremental(self):
        self.push("task_started")
        data = self.path.read_bytes()
        self.path.write_bytes(data[:-1])
        self.assertEqual("idle", self.read()[1]["state"])
        with self.path.open("ab") as f:
            f.write(b"\n")
        self.assertEqual("thinking", self.read()[1]["state"])
        self.path.write_bytes(b"")
        self.assertEqual("idle", self.read()[1]["state"])

    def test_activity_and_privacy(self):
        self.push("task_started")
        self.push(None, "turn_context", model="gpt-test", cwd="/private/example")
        self.push("token_count", info=dict(model_context_window=1000, last_token_usage=dict(total_tokens=250)))
        self.push("function_call", "response_item", arguments="private", name="private")
        u, s = self.read(2)
        self.assertNotIn("private", json.dumps([u, s]))
        self.assertEqual(("working", 25, "gpt-test", 2), (s["state"], s["contextPct"], s["model"], s["elapsedSec"]))
        self.push("function_call_output", "response_item")
        self.assertEqual("thinking", self.read()[1]["state"])
        self.assertEqual("idle", self.read(301)[1]["state"])
        self.push("task_complete", at=NOW+5)
        self.assertEqual("done", self.read(5)[1]["state"])
        self.assertEqual("idle", self.read(20)[1]["state"])
        self.push("turn_aborted", at=NOW+21)
        self.assertEqual("error", self.read(21)[1]["state"])

    def test_multiple_sessions(self):
        self.push("task_started")
        self.path = self.root / "rollout-b.jsonl"
        self.push("task_started", at=NOW+1)
        self.assertEqual(2, self.read(1)[1]["activeCount"])
        self.push("task_complete", at=NOW+2)
        self.assertEqual("thinking", self.read(2)[1]["state"])

    def test_http(self):
        with self.assertRaises(ValueError):
            server(("127.0.0.1", 0), self.root, "")
        with server(("127.0.0.1", 0), self.root, "test") as http:
            worker = threading.Thread(target=http.serve_forever)
            worker.start()
            try:
                for route, auth, expected in [("/health", "", 200), ("/status", "", 401),
                        ("/usage", "wrong", 401), ("/usage?force=1", "test", 200),
                        ("/status", "test", 200), ("/unknown", "test", 404)]:
                    client = HTTPConnection(*http.server_address, timeout=3)
                    client.request("GET", route, headers={"Authorization": "Bearer " + auth})
                    response = client.getresponse()
                    self.assertEqual(expected, response.status)
                    self.assertIsInstance(json.loads(response.read()), dict)
                    client.close()
            finally:
                http.shutdown()
                worker.join()
