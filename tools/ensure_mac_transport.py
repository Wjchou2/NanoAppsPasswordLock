"""Build the repository's USB helper when a source checkout lacks it."""
from pathlib import Path
import shutil
import subprocess


def ensure_mac_transport(root):
    root = Path(root)
    source = root / "tools/macos/ipod_sg_raw.c"
    binary = source.with_suffix("")
    if binary.is_file() and binary.stat().st_mtime >= source.stat().st_mtime:
        return binary
    if not shutil.which("xcrun"):
        raise RuntimeError("Install Apple Command Line Tools with xcode-select --install, then retry.")
    print("Preparing the Nano USB helper…", flush=True)
    subprocess.run(["xcrun", "clang", "-O2", "-Wno-deprecated-declarations",
                    "-framework", "IOKit", "-framework", "CoreFoundation",
                    "-o", str(binary), str(source)], check=True)
    return binary
