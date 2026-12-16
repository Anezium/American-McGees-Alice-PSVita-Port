import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from stage_data import LOOSE, PACKS, stage


class StageTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.pc = self.root / "pc"
        self.out = self.root / "private" / "Alice1"
        # Lowercase input simulates a case-sensitive install with different spellings.
        for name in LOOSE + PACKS + ("pak99_mod.pk3", "unexpected.tga", "INT/save.sav", "boot-test"):
            path = self.pc / name.lower()
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode("ascii"))

    def test_only_canonical_files(self):
        hashes = stage(self.pc, self.out)
        self.assertEqual(len(hashes), 34)
        files = {p.relative_to(self.out / "base").as_posix(): p.read_bytes()
                 for p in self.out.rglob("*") if p.is_file()}
        self.assertEqual(files, {p: p.encode("ascii") for p in LOOSE + PACKS})

    def test_reuse(self):
        (self.pc / PACKS[0]).unlink()
        hashes = stage(self.pc, self.out, True)
        self.assertEqual(set(hashes), set(LOOSE))
        self.assertEqual(len(hashes), 28)
        self.assertFalse(list(self.out.rglob("*.pk3")))

    def test_existing_folder(self):
        self.out.mkdir(parents=True)
        slot = self.out / "save.sav"
        slot.write_bytes(b"unchanged")
        with self.assertRaises(FileExistsError):
            stage(self.pc, self.out)
        self.assertEqual(list(self.out.iterdir()), [slot])
        self.assertEqual(slot.read_bytes(), b"unchanged")

    def test_missing_file(self):
        (self.pc / "int" / "title.urc").unlink()
        with self.assertRaisesRegex(ValueError, "title.urc"):
            stage(self.pc, self.out)
        self.assertFalse(self.out.exists())

    def test_damaged_copy(self):
        with patch("stage_data.shutil.copyfile", lambda _, dst: dst.write_bytes(b"wrong")):
            with self.assertRaisesRegex(OSError, "Copy mismatch"):
                stage(self.pc, self.out)
        self.assertFalse(self.out.exists())
        self.assertFalse(list(self.out.parent.iterdir()))

    def test_in_place(self):
        with self.assertRaises(ValueError):
            stage(self.pc, self.pc / "nested")

    def test_linked_inputs(self):
        path = self.pc / "bind_pc.scr"
        path.unlink()
        try:
            path.symlink_to(self.pc / "default_pc.cfg")
        except OSError:
            self.skipTest("symlinks unavailable")
        with self.assertRaisesRegex(ValueError, "linked input"):
            stage(self.pc, self.out)


    def test_include_loc(self):
        (self.pc / "loc").mkdir()
        (self.pc / "loc" / "base_f.pk3").write_bytes(b"french-pack")
        (self.pc / "loc" / "pak5_russian.pk3").write_bytes(b"russian-pack")
        (self.pc / "loc" / "readme.txt").write_bytes(b"ignored")
        (self.pc / "fra").mkdir()
        (self.pc / "fra" / "legalplate.tga").write_bytes(b"fra-legal")
        hashes = stage(self.pc, self.out, reuse_packs=True, include_loc=True)
        self.assertIn("loc/base_f.pk3", hashes)
        self.assertIn("loc/pak5_russian.pk3", hashes)
        self.assertIn("FRA/legalplate.tga", hashes)
        self.assertNotIn("loc/readme.txt", hashes)


if __name__ == "__main__":
    unittest.main()
