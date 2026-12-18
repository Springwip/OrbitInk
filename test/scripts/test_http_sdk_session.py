#!/usr/bin/env python3
"""Exercise the pinned SDK client with the app's session framing policy, twice: on the pinned
header as the simulators build it, and with SDK patch 0007 (strict chunked trailers) as the
device firmwares build it (custom_sdk_patches in platformio.ini)."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
sdk = root / "freeink-sdk/libs/network/SecureNet"
patch = root / "patches/freeink-sdk/0007-chunked-trailer-strict.patch"
MARKER = "FREEINK_SECURE_HTTP_STRICT_CHUNKED_TRAILERS"


def build_and_run(temp: Path, name: str, include: Path) -> None:
    binary = temp / name
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g",
                    "-I" + str(sdk / "test/host/stubs"), "-I" + str(include),
                    "-I" + str(root / "src"),
                    str(root / "test/http_downloader/sdk_session/SdkSessionTest.cpp"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)


with tempfile.TemporaryDirectory(prefix="crossink-sdk-session-") as temp_name:
    temp = Path(temp_name)
    header = "libs/network/SecureNet/include/SecureHttpClient.h"
    pinned = temp / "pinned"
    patched = temp / "patched"
    for tree in (pinned, patched):
        shutil.copytree(sdk / "include", (tree / header).parent)
    text = (sdk / "include/SecureHttpClient.h").read_text(encoding="utf-8")
    if MARKER in text:  # a device build already applied the SDK patches to the working tree
        (patched / header).write_text(text, encoding="utf-8")
        subprocess.run(["patch", "-s", "-R", "-p1", "-d", str(patched), "-o", str(pinned / header), "-i",
                        str(patch), str(patched / header)], check=True)
    else:
        (pinned / header).write_text(text, encoding="utf-8")
        shutil.copy(pinned / header, patched / header)
        subprocess.run(["patch", "-s", "-p1", "-d", str(patched), "-i", str(patch)], check=True)
    assert MARKER not in (pinned / header).read_text(encoding="utf-8")
    assert MARKER in (patched / header).read_text(encoding="utf-8")
    build_and_run(temp, "sdk-session-pinned", pinned / "libs/network/SecureNet/include")
    build_and_run(temp, "sdk-session-patched", patched / "libs/network/SecureNet/include")
