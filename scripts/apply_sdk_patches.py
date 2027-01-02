"""Apply the fork's pending FreeInk SDK patches to the submodule's working tree.

The SDK is maintained upstream; changes OrbitInk needs before upstream ships them (or
before OrbitInk moves its SDK pin) live in patches/freeink-sdk/. Each environment names
the patches it takes in `custom_sdk_patches` (file names, space or newline separated):

- metalio_eink4plus: a second touch detection when the controller did not answer at boot
  (0004), a display whose framebuffers are refused reported as not ready (0011, which
  also changes the SDK's nested submodule libs/display/epdiy), and the SD card at the maker's
  20 MHz (0013). The maker's settings too for the I2C bus, 100 kHz (0016), VCOM, 1200 mV and
  no longer a measurement at each start (0017), and the Wi-Fi power (0019). Internal flash
  writes can wait for the end of a refresh (0018, src/platform/metalio/FlashGate.cpp), and
  the greys of a small change for the reader to stop (0020). A frame that failed is counted and
  drawn again (0022). The SDK has driven this board
  itself since dae6a49: patches 0001 and 0002 are gone (do not reuse those numbers).

- eego_a4: menu and screen changes drive unchanged black again, as before freeink-sdk
  cdc110f; only progress windows hold it (0005, beta.3 physical report D1/D3). The SDK
  since f588436 carries the bounded display BUSY waits that patch 0003 backported (do not reuse
  that number).
  0012 lets the application draw during the black and white refresh of display(), as it
  already could during a gray one. 0011 is kept for a pending patch.

- both: SecureClient verifies server certificates by default, against the trust the
  application sets (0006, beta.3 n° 2; src/network/ServerTrust.cpp). It also names the
  TLS version and cipher suite of a connection, for the logs (0015 until then, do not reuse
  that number).

- both and the simulator: progressive JPEGs decoded at the scale the target needs (0008)
  and the image tone mapper's panel levels, Sierra Lite and paper snap (0009), beta.6
  images. Native tests compile a patched copy instead (scripts/sdk_patched_copy.py).

- both and the simulator: upstream FreeType fixes on the bundled 2.13.3 (0014, 0023), until the SDK takes them.

Each patch is applied once and skipped when it is already there. That check reverses each
patch alone, so two patches must never change the same lines: extend the older patch
instead of adding one over it. Patches for another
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


def git_apply(patch, *args):
    return subprocess.run(["git", "-C", str(sdk), "apply", *args, str(patch)], capture_output=True)


patches = [root / "patches/freeink-sdk" / name for name in wanted]
for patch in patches:
    if not patch.is_file():
        raise RuntimeError(f"Missing SDK patch {patch.name} (patches/freeink-sdk)")
    if git_apply(patch, "--reverse", "--check").returncode == 0:
        continue  # already applied
    result = git_apply(patch)
    if result.returncode != 0:
        # Usually an older version of this patch (or a local edit) is already in the tree:
        # neither the new version nor its reverse applies on top of it.
        raise RuntimeError(
            f"Cannot apply {patch.name} to freeink-sdk: {result.stderr.decode().strip()}\n"
            "If the SDK holds an older version of an OrbitInk patch (it changed since this checkout "
            "last built), reset it and build again: git -C freeink-sdk checkout . && git -C freeink-sdk clean -fd "
            "&& git -C freeink-sdk/libs/display/epdiy checkout ."
        )
    # A positive check: git apply can succeed and change nothing (run inside another
    # repository, it skips the paths outside its folder). The patch must now be reversible.
    if git_apply(patch, "--reverse", "--check").returncode != 0:
        raise RuntimeError(f"{patch.name} reported applied, but freeink-sdk does not hold it")
    print(f"Applied {patch.name} to freeink-sdk")

# A later patch can hide an earlier one, and the next build would then fail to recognise it.
for patch in patches:
    if git_apply(patch, "--reverse", "--check").returncode != 0:
        raise RuntimeError(f"{patch.name} is no longer recognised once every patch is applied: another one is too close")
