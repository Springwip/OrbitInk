"""Run the FreeInk SDK display host tests on the SDK as the EEGO A4 build patches it.

The A4 build applies patches/freeink-sdk/<custom_sdk_patches> to the submodule before
compiling (scripts/apply_sdk_patches.py). This test applies the same list to a clean
export of the pinned SDK and runs the SDK's own host tests for the bus and the A4
driver, so a patch that breaks them (or a host test it forgot to carry) fails here.
"""

import configparser
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SDK = ROOT / "freeink-sdk"
HOST_TESTS = ("run_bus.py", "run_uc8279c_a4.py")


def a4_patches():
    config = configparser.ConfigParser(interpolation=None, strict=False)
    config.read(ROOT / "platformio.ini")
    patches = config.get("eego_a4_base", "custom_sdk_patches", fallback="").split()
    if not patches:
        sys.exit("FAIL: [eego_a4_base] lists no custom_sdk_patches")
    return patches


def main():
    with tempfile.TemporaryDirectory(prefix="sdk-a4-") as directory:
        tree = Path(directory)
        archive = subprocess.run(["git", "-C", str(SDK), "archive", "HEAD"], check=True, capture_output=True).stdout
        subprocess.run(["tar", "-x", "-C", str(tree)], input=archive, check=True)
        for name in a4_patches():
            subprocess.run(["git", "apply", "--directory=", str(ROOT / "patches/freeink-sdk" / name)], cwd=tree,
                           check=True)
            print(f"applied {name}")
        host = tree / "libs/display/FreeInkDisplay/test/host"
        for script in HOST_TESTS:
            subprocess.run([sys.executable, str(host / script)], cwd=host, check=True)
    print("PASS: SDK display host tests on the A4-patched SDK")


if __name__ == "__main__":
    main()
