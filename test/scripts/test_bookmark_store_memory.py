#!/usr/bin/env python3
"""Compile and run the production bookmark store with forced allocation failures, under
AddressSanitizer and UndefinedBehaviorSanitizer (leak detection included).

The sources and include folders come from test/bookmark_store/CMakeLists.txt, the native
suite's own target, so this launcher cannot fall behind its dependencies.
"""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TARGET = ROOT / "test/bookmark_store"
# What test/CMakeLists.txt adds to every test: crosspoint_test_common and lib/StoragePaths.
COMMON_INCLUDES = [ROOT, ROOT / "lib", ROOT / "lib/MemoryBudget", ROOT / "lib/StoragePaths"]


def cmake_list(text, command, target):
    match = re.search(command + r"\(\s*" + target + r"\b(.*?)\)", text, re.S)
    if not match:
        sys.exit(f"{command}({target} ...) not found in {TARGET / 'CMakeLists.txt'}")
    words = match.group(1).split()
    return [w for w in words if w not in ("PRIVATE", "PUBLIC", "INTERFACE")]


def resolve(word):
    path = word.replace("${REPO_ROOT}", str(ROOT))
    return Path(path) if Path(path).is_absolute() else TARGET / path


def main():
    text = (TARGET / "CMakeLists.txt").read_text()
    sources = [resolve(w) for w in cmake_list(text, "add_executable", "BookmarkStoreTest")]
    includes = [resolve(w) for w in cmake_list(text, "target_include_directories", "BookmarkStoreTest")]
    includes += COMMON_INCLUDES
    sanitize = ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-g"]
    flags = [*sanitize, *["-I" + str(path) for path in includes]]
    with tempfile.TemporaryDirectory(prefix="orbitink-bookmark-store-") as folder:
        objects = []
        for index, source in enumerate(sources):
            obj = Path(folder) / f"{index}-{source.stem}.o"
            if source.suffix == ".c":
                command = ["cc", "-c", *flags, str(source), "-o", str(obj)]
            else:
                command = ["c++", "-std=c++20", "-fno-exceptions", "-UNDEBUG", "-c", *flags, str(source), "-o",
                           str(obj)]
            subprocess.run(command, check=True)
            objects.append(str(obj))
        binary = Path(folder) / "BookmarkStoreTest"
        subprocess.run(["c++", *sanitize, *objects, "-o", str(binary)], check=True)
        env = {"ASAN_OPTIONS": "detect_leaks=1:halt_on_error=1", "UBSAN_OPTIONS": "halt_on_error=1"}
        subprocess.run([str(binary)], check=True, env=env)
    print("Bookmark store low-memory regression passed under ASan/UBSan")


if __name__ == "__main__":
    main()
