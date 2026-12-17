# SPDX-License-Identifier: GPL-2.0-only
"""Exercise the actual packaged menus, including language-specific overrides."""
import re
import tempfile
import unittest
import zipfile
from pathlib import Path

from ui.pack_vita_ui import pack


class SaveMenuTest(unittest.TestCase):
    def test_controller_focus_and_click_targets(self):
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp) / "pak9_vita_ui.pk3"
            pack(archive)
            with zipfile.ZipFile(archive) as pak:
                shaders = pak.read("scripts/vita_ui.shader").decode("latin-1")
                for lang in ("INT", "FRA", "DEU", "ESN"):
                    with self.subTest(lang=lang):
                        menu = pak.read(f"{lang}/loadsave2.urc").decode("latin-1")
                        blocks = re.findall(r"resource\s+(\w+)\s*\{([^}]*)\}", menu)
                        buttons = [body for kind, body in blocks if kind == "Button"]
                        self.assertRegex(menu, r'FakkLoadGameClass\s*\{[^}]*ordernumber\s+1')
                        for button in buttons:
                            self.assertRegex(button, r"allowactivate\s+false")
                            self.assertIn("stuffcommand", button)
                        self.assertNotIn("triggerwait", menu)
                        commands = {
                            re.search(r'name\s+"([^"]+)"', b)[1]:
                            re.search(r'stuffcommand\s+"([^"]+)"', b)[1].removesuffix("\\n")
                            for b in buttons
                        }
                        for slot in range(1, 7):
                            shot = "LoadSaveShot_alpha" if slot == 1 else f"LoadSaveShot{slot}_alpha"
                            for target in (shot, f"LoadButton{slot}"):
                                self.assertEqual(commands[target], f"widgetcommand LoadSaveList selecttab {slot}")
                        for target, action in (("LoadingButton", "loadgame"), ("SaveButton", "savegame"),
                                               ("DeleteButton", "requestdelete"), ("PrevPage", "prevpage"),
                                               ("NextPage", "nextpage")):
                            self.assertEqual(commands[target], f"widgetcommand LoadSaveList {action}")
                        self.assertIn("removegame", commands["DeleteYES"])
                        self.assertNotIn("removegame", commands["DeleteNO"])
                        for icon in ("circle", "cross", "square", "triangle"):
                            asset = f"ui/vita/btn_{icon}"
                            overlays = [(kind, b) for kind, b in blocks if asset in b]
                            self.assertEqual(len(overlays), 1)
                            self.assertEqual(overlays[0][0], "Label")
                            self.assertIn("noinput", overlays[0][1])
                            self.assertIn(f"clampmap {asset}.tga", shaders)
                            self.assertGreater(len(pak.read(f"{asset}.tga")), 18)


if __name__ == "__main__":
    unittest.main()
