#!/usr/bin/env python3
"""Remove only the native system-passcode files, then reboot over USB.

No passcode contents are read or printed. Run with one Nano connected.
"""
from pathlib import Path
import argparse
import os
import subprocess
import sys

PASSCODE_NAMES = ("_locked", "_unlocked")


def remove_passcode_files(volume):
    volume = Path(volume).resolve(strict=True)
    folder = volume / "iPod_Control" / "Device"
    # Never follow an unexpected symlink outside the selected iPod volume.
    for parent in (volume / "iPod_Control", folder):
        if parent.is_symlink() or not parent.is_dir():
            raise RuntimeError("The Nano passcode folder is missing or unsafe.")
    files = [folder / name for name in PASSCODE_NAMES]
    for file in files:
        if file.is_symlink() or (file.exists() and not file.is_file()):
            raise RuntimeError("An unexpected passcode file was found; nothing removed.")
    removed = 0
    for file in files:
        if file.exists():
            file.unlink()
            removed += 1
    return removed


def main():
    argparse.ArgumentParser(description=__doc__).parse_args()
    if sys.platform != "darwin":
        raise RuntimeError("Run this script on a Mac with the Nano connected by USB.")
    from macos_transport import MacDevice
    root = Path(__file__).resolve().parents[1]
    from ensure_mac_transport import ensure_mac_transport
    ensure_mac_transport(root)
    device = MacDevice(root)
    volume = device.mount()
    count = remove_passcode_files(volume)
    os.sync()
    print(f"Removed {count} passcode file(s). Restarting the Nano…", flush=True)
    # A restart clears the native credential cache and the resident lock gate.
    subprocess.run([sys.executable, str(root / "start"), "--local", "reboot"], check=True)
    print("Passcode removed. You can set a new code in Passcode Test.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"Could not finish removing the passcode: {error}", file=sys.stderr)
        print("If the files were removed but restart failed, restart the Nano manually.", file=sys.stderr)
        raise SystemExit(1)
