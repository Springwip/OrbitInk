"""Apply the fork's pending FreeInk SDK patches to the submodule's working tree.

The SDK is maintained upstream; changes OrbitInk needs before upstream ships them (or
before OrbitInk moves its SDK pin) live in patches/freeink-sdk/. Each environment names
the patches it takes in `custom_sdk_patches` (file names, space or newline separated):

- metalio_eink4plus: the ESP32-S31 / ESP-IDF 6 port and the E-Ink 4 Plus board (0001, 0002);
- eego_a4: the bounded display BUSY waits backported from freeink-sdk 6143da0 (0003).

Each patch is applied once and skipped when it is already there. Patches for another
environment may already be in the tree (one checkout builds both targets); every
change in them is guarded so the other targets compile as before.
"""

import subprocess
from pathlib import Path

Import("env")

root = Path(env.subst("$PROJECT_DIR"))
sdk = root / "freeink-sdk"
wanted = env.GetProjectOption("custom_sdk_patches", "").split()
if not wanted:
    raise RuntimeError("apply_sdk_patches.py: this environment lists no custom_sdk_patches")
for name in wanted:
    patch = root / "patches/freeink-sdk" / name
    if not patch.is_file():
        raise RuntimeError(f"Missing SDK patch {name} (patches/freeink-sdk)")

    def git(*args):
        return subprocess.run(["git", "-C", str(sdk), "apply", *args, str(patch)], capture_output=True)

    if git("--reverse", "--check").returncode == 0:
        continue  # already applied
    result = git()
    if result.returncode != 0:
        raise RuntimeError(f"Cannot apply {patch.name} to freeink-sdk: {result.stderr.decode().strip()}")
    print(f"Applied {patch.name} to freeink-sdk")
