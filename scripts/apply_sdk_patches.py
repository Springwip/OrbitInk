"""Apply the fork's pending FreeInk SDK patches (S31 env only).

The SDK is maintained upstream; changes it needs for the ESP32-S31 / ESP-IDF 6
live in patches/freeink-sdk/ until upstream takes them. Each patch is applied to
the submodule's working tree once, and skipped when it is already there. Every
change in them is guarded so that the S3 and C3 builds compile as before.
"""

import subprocess
from pathlib import Path

Import("env")

root = Path(env.subst("$PROJECT_DIR"))
sdk = root / "freeink-sdk"
for patch in sorted((root / "patches/freeink-sdk").glob("*.patch")):
    def git(*args):
        return subprocess.run(["git", "-C", str(sdk), "apply", *args, str(patch)], capture_output=True)

    if git("--reverse", "--check").returncode == 0:
        continue  # already applied
    result = git()
    if result.returncode != 0:
        raise RuntimeError(f"Cannot apply {patch.name} to freeink-sdk: {result.stderr.decode().strip()}")
    print(f"Applied {patch.name} to freeink-sdk")
