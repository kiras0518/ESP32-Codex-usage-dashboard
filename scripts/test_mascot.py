import base64
import json
import re
import shutil
import struct
import subprocess
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "src/display/mascot_frames.h").read_text()
BIN = (ROOT / "assets/mascot/frames.bin").read_bytes()


class MascotAssetTests(unittest.TestCase):
    def test_header_index_matches_the_embedded_pixels(self):
        table = HEADER.split("MASCOT_FRAMES[] = {", 1)[1].split("};", 1)[0]
        frames = [tuple(map(int, m)) for m in re.findall(r"\{(\d+), (\d+), (\d+), (\d+), (\d+)\}", table)]
        end = 0
        for offset, w, h, x, y in frames:
            self.assertEqual(offset, end)
            self.assertEqual(struct.unpack_from("<4H", BIN, offset), (w, h, x, y))
            end += 8 + w * h * 2
        self.assertEqual(end, len(BIN))
        self.assertIn(f"MASCOT_BIN_SIZE = {len(BIN)};", HEADER)

    def test_animation_steps_point_at_real_frames(self):
        count = HEADER.count("// row ")
        steps = re.findall(r"_STEPS\[\] = \{(.*)\};", HEADER)
        self.assertTrue(steps)
        for line in steps:
            for frame, ms in re.findall(r"\{(\d+), (\d+)\}", line):
                self.assertLess(int(frame), count)
                self.assertGreater(int(ms), 0)

    def test_layout_preview_embeds_the_same_frames(self):
        html = (ROOT / "docs/layout-preview.html").read_text()
        data = json.loads(re.search(r"(?m)^const MASCOT_DATA = (.*);$", html).group(1))
        self.assertEqual(base64.b64decode(data["bin"]), BIN)
        for name, steps in data["anims"].items():
            table = ", ".join(f"{{{f}, {ms}}}" for f, ms in steps)
            self.assertIn(f"MASCOT_{name.upper()}_STEPS[] = {{{table}}};", HEADER)

    def test_firmware_embeds_the_frames(self):
        self.assertIn("board_build.embed_files = assets/mascot/frames.bin",
                      (ROOT / "platformio.ini").read_text())


@unittest.skipUnless(shutil.which("node"), "node is not installed")
class SettingsPageMascotTests(unittest.TestCase):
    """Runs the settings page's own loader: load, failure, then recovery."""

    def test_load_failure_and_recovery(self):
        source = (ROOT / "src/web/web_server.cpp").read_text()
        loader = source.split("const mascotFrames = {}", 1)[1].split("function drawPreview()", 1)[0]
        script = "const mascotFrames = {}" + loader + r"""
const assert = require('assert');
let clock = 0, online = false, requests = [], redraws = 0, painted;
Date.now = () => clock;
global.drawPreview = () => { redraws++; };
global.document = { createElement: () => ({ getContext: () => ({
  createImageData: (w, h) => ({ data: new Uint8ClampedArray(w * h * 4) }),
  putImageData: image => { painted = image.data; } }) }) };
// One 3x1 frame at (3, 4): red, blue, background; big-endian RGB565.
const body = Uint8Array.from([3,0, 1,0, 3,0, 4,0, 0xF8,0x00, 0x00,0x1F, 0x10,0x86]).buffer;
global.fetch = async url => { requests.push(url); return online
  ? { ok: true, arrayBuffer: async () => body } : { ok: false, status: 503 }; };
const settle = () => new Promise(resolve => setImmediate(resolve));
(async () => {
  assert.strictEqual(mascotStill('working'), undefined); await settle();
  assert.strictEqual(mascotStill('working'), undefined);
  assert.deepStrictEqual(requests, ['/api/mascot?name=run_right']);   // no retry storm
  assert.strictEqual(redraws, 0);
  online = true; clock = MASCOT_RETRY_MS;
  mascotStill('working'); await settle();
  const frame = mascotStill('working');
  assert.deepStrictEqual([frame.canvas.width, frame.canvas.height, frame.x, frame.y], [3, 1, 3, 4]);
  assert.deepStrictEqual([...painted].slice(0, 8), [255,0,0,255, 0,0,255,255]);
  assert.strictEqual(painted[11], 0);                                  // background is clear
  assert.strictEqual(redraws, 1);
  mascotStill('working'); assert.strictEqual(requests.length, 2);     // cached
  console.log('ok');
})().catch(error => { console.error(error); process.exit(1); });
"""
        result = subprocess.run(["node", "-e", script], capture_output=True, text=True)
        self.assertEqual((result.returncode, result.stdout.strip()), (0, "ok"), result.stderr)

    def test_page_clears_the_background_the_frames_were_baked_on(self):
        source = (ROOT / "src/web/web_server.cpp").read_text()
        baked = re.search(r"MASCOT_BG = 0x(\w+);", HEADER).group(1)
        self.assertIn(f"MASCOT_BG = 0x{baked};", source)

    def test_page_asks_only_for_names_the_device_knows(self):
        names = set(re.findall(r'\{"(\w+)", \d+, \d+, \d+, MASCOT_', HEADER))
        display = (ROOT / "src/display/display.cpp").read_text()
        screens = set(re.findall(r'return "(\w+)"', display.split("displayScreenName()", 1)[1]))
        needed = {"run_right" if s == "working" else s for s in screens - {"usage"}}
        self.assertLessEqual(needed, names)


if __name__ == "__main__":
    unittest.main()
