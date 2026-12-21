"""Copy FreeInk SDK libraries into a build folder with the fork's SDK patches applied.

Firmware builds apply patches/freeink-sdk to the submodule's working tree
(scripts/apply_sdk_patches.py). Native tests must compile the same code without
touching the submodule, so test/CMakeLists.txt asks this script for a patched copy:

  sdk_patched_copy.py DEST --libs libs/assets/ImageToneMapper ... --patches 0009-....patch ...

Each library folder is copied afresh from freeink-sdk/ to DEST/, then each patch is
applied to the copy with GNU patch, limited to the copied folders. A patch already in
the source tree (a device build applied it there) is detected by a dry reverse and
skipped.
"""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def run_patch(dest, patch, *extra):
    return subprocess.run(["patch", "-p1", "--batch", "--silent", "-d", str(dest), *extra, "-i", str(patch)],
                          capture_output=True, text=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("dest")
    parser.add_argument("--libs", nargs="+", required=True)
    parser.add_argument("--patches", nargs="+", required=True)
    args = parser.parse_args()
    dest = Path(args.dest)
    for lib in args.libs:
        target = dest / lib
        if target.exists():
            shutil.rmtree(target)
        shutil.copytree(ROOT / "freeink-sdk" / lib, target)
    for name in args.patches:
        patch = ROOT / "patches/freeink-sdk" / name
        if not patch.is_file():
            sys.exit(f"Missing SDK patch {name} (patches/freeink-sdk)")
        if run_patch(dest, patch, "--dry-run", "--reverse", "--force").returncode == 0:
            continue  # already in the copied sources
        result = run_patch(dest, patch, "--forward")
        if result.returncode != 0:
            sys.exit(f"Cannot apply {name} to the SDK copy in {dest}:\n{result.stdout}{result.stderr}")


if __name__ == "__main__":
    main()
