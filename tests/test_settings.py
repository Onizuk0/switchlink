"""Check the source assets and translations without requiring a Switch build."""
import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class SettingsTests(unittest.TestCase):
    def test_row_icons_are_distinct(self):
        source = (ROOT / "src/ui/app_ui.cpp").read_text()
        rows = source.split("struct SettingRowInfo", 1)[1].split("const int n =", 1)[0]
        choices = dict(re.findall(r'const char\* (\w+_ico)\s*=\s*([^;]+);', rows))
        icons = {}
        for category, value, desc in re.findall(
                r'"(icons|buttons)",\s*("[\w-]+"|\w+_ico),\s*"(desc_\w+)"', rows):
            names = re.findall(r'"([\w-]+)"', choices.get(value, value))
            self.assertTrue(names, desc)
            for name in names:
                path = ROOT / "assets" / category / f"{name}_512x512.png"
                self.assertTrue(path.is_file(), path)
                self.assertNotIn(path, icons, f"{desc} and {icons.get(path)} share {name}")
                icons[path] = desc
        self.assertTrue({"desc_net_test", "desc_auto_reconnect", "desc_bridge",
                         "desc_low_lat_vid", "desc_fast_input"} <= set(icons.values()))

    def test_translations_without_english_fallback(self):
        source = (ROOT / "src/core/i18n_defaults.inc").read_text()
        translations = dict(re.findall(r'add\("(\w+)", \{(.*)\}\);', source))
        for key in ("bridge_alpha", "bridge_add_pc", "about_title", "update_warning",
                    "update_download", "prompt_cancel", "prompt_continue"):
            self.assertIn(key, translations)
        for key, values in translations.items():
            if key.startswith(("bridge_", "desc_bridge", "about_", "update_", "prompt_")):
                texts = json.loads("[" + values + "]")
                self.assertEqual(len(texts), 8, key)
                self.assertTrue(all(text.strip() for text in texts), key)

    def test_about_qr_assets(self):
        for name in ("tg", "github_issues"):
            png = ROOT / "assets/qr" / f"{name}_qr.png"
            self.assertTrue(png.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), name)


if __name__ == "__main__":
    unittest.main()
