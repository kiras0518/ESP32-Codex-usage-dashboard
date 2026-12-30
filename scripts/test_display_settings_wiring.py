import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


class DisplaySettingsWiringTests(unittest.TestCase):
    def test_web_preview_reads_every_display_checkbox(self):
        source = (ROOT / "src/web/web_server.cpp").read_text()
        preview = source.split("function drawPreview()", 1)[1].split(
            "document.querySelectorAll('input[type=checkbox]')", 1
        )[0]

        for key in (
            "showUsagePct",
            "showProgressBar",
            "show7dPct",
            "showResetTime",
        ):
            self.assertIn(
                f"{key}: document.getElementById('{key}').checked", preview
            )

        self.assertIn("if(options.show7dPct)", preview)
        self.assertIn("if(options.showProgressBar&&b.available)", preview)
        self.assertIn("if(options.showResetTime&&b.resetsAt)", preview)

    def test_firmware_renderer_uses_every_display_setting(self):
        source = (ROOT / "src/display/display.cpp").read_text()

        for condition in (
            "if (g_settings.showUsagePct)",
            "if (g_settings.showProgressBar && u.available)",
            "if (g_settings.showProgressBar && block.available)",
            "if (g_settings.show7dPct)",
            "if (g_settings.showResetTime && u.resetsAt[0])",
            "if (g_settings.showResetTime && block.resetsAt[0])",
        ):
            self.assertIn(condition, source)

    def test_previews_use_the_lcd_card_titles(self):
        lcd = (ROOT / "src/display/display.cpp").read_text()
        web = (ROOT / "src/web/web_server.cpp").read_text()
        layout = (ROOT / "docs/layout-preview.html").read_text()

        for title in ("CODEX 5H", "CODEX 7D"):
            self.assertIn(f'usageCard("{title}"', lcd)
            self.assertIn(f"card('{title}'", web)
            self.assertIn(f"usageCard('{title}'", layout)

    def test_first_setup_opens_the_required_proxy_fields(self):
        web = (ROOT / "src/web/web_server.cpp").read_text()
        proxy = (ROOT / "proxy/codex_usage_proxy.py").read_text()

        self.assertIn('<details id="proxySetup">', web)
        self.assertIn(
            "if (!cfg.proxyUrl) document.getElementById('proxySetup').open = true;", web
        )
        self.assertIn('os.getenv("PORT", "8787")', proxy)
        self.assertIn("http://192.168.x.x:8787/usage", web)

    def test_only_portal_use_pauses_the_wifi_search(self):
        wifi = (ROOT / "src/network/wifi_manager.cpp").read_text()
        main = (ROOT / "src/main.cpp").read_text()
        web = (ROOT / "src/web/web_server.cpp").read_text()

        self.assertIn(
            "if (!g_hasStation || portalInUse || WiFi.status() == WL_CONNECTED) return;",
            wifi,
        )
        self.assertIn("wifiMaintain(webServerPortalInUse());", main)
        self.assertIn('if (req->hasParam("editing")) markPortalUsed();', web)
        self.assertIn("touched ? '?editing=1' : ''", web)

    def test_saved_settings_trigger_immediate_display_update(self):
        main = (ROOT / "src/main.cpp").read_text()
        web = (ROOT / "src/web/web_server.cpp").read_text()

        self.assertIn("webServerConsumeSettingsChanged()", main)
        self.assertIn("|| settingsChanged", main)
        self.assertGreaterEqual(web.count("markSettingsChanged();"), 2)


if __name__ == "__main__":
    unittest.main()
