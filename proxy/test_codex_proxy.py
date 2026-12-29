import json
import unittest
from unittest.mock import patch
import codex_proxy as c


class CodexTests(unittest.TestCase):
    def test_duration_and_expiry(self):
        data = {"rate_limit": {"secondary_window": dict(limit_window_seconds=18000,
                                                        used_percent=0, reset_at=200)}}
        self.assertEqual(c.windows(data, 100)["fiveHour"]["utilization"], 0)
        self.assertFalse(c.windows(data, 200))

    def test_activity(self):
        lines = []
        for action, expected in zip(["task_started", "token_count", "task_complete", "turn_aborted"],
                                    ["thinking", "working", "done", "error"]):
            lines.append(json.dumps(dict(timestamp="1970-01-01T00:01:40Z",
                                         type="event_msg", payload=dict(type=action))))
            self.assertEqual(c.activity(lines, 101)["state"], expected)
        self.assertEqual(c.activity(lines, 200)["state"], "idle")

    def test_offline(self):
        data = {"rate_limit": {"primary_window": dict(limit_window_seconds=604800,
                                                      used_percent=45, reset_at=200)}}
        with patch.object(c, "cache", data), patch.object(c, "binding", (None, "test")), \
             patch.object(c, "retry", 0), patch.object(c.time, "time", return_value=100), \
             patch.object(c.Path, "read_text", return_value='{"tokens":{"access_token":"test"}}'), \
             patch.object(c.urllib.request, "build_opener", side_effect=OSError):
            self.assertTrue(c.usage()["stale"])
            self.assertEqual(c.usage()["sevenDay"]["utilization"], 45)
