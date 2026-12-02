import tempfile
import unittest
from pathlib import Path
from reset_nano_passcode import remove_passcode_files


class ResetTests(unittest.TestCase):
    def test_removes_only_code_files_and_can_repeat(self):
        with tempfile.TemporaryDirectory() as tmp:
            volume = Path(tmp)
            folder = volume / "iPod_Control/Device"
            folder.mkdir(parents=True)
            for name in ("_locked", "_unlocked", "Preferences"):
                (folder / name).write_bytes(b"test fixture")
            self.assertEqual(remove_passcode_files(volume), 2)
            self.assertEqual((folder / "Preferences").read_bytes(), b"test fixture")
            self.assertEqual(remove_passcode_files(volume), 0)

    def test_rejects_symlink_before_removing_anything(self):
        with tempfile.TemporaryDirectory() as tmp:
            volume = Path(tmp)
            folder = volume / "iPod_Control/Device"
            folder.mkdir(parents=True)
            code = folder / "_locked"
            code.write_bytes(b"test fixture")
            (folder / "_unlocked").symlink_to(code)
            with self.assertRaises(RuntimeError):
                remove_passcode_files(volume)
            self.assertTrue(code.exists())


if __name__ == "__main__":
    unittest.main()
