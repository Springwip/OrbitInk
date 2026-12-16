#!/usr/bin/env python3
"""Checks that patch_simulator_package.py can run again on a patched package.

Run it on a freshly installed, unpatched package (before the patcher itself):

    pio pkg install -e eego-a4-simulator
    python3 test/integration/ci/test_patch_simulator_package.py eego-a4-simulator

It works on copies in a temporary folder and never touches .pio/. Two cases:
  1. Patching twice: the second run changes nothing.
  2. A package patched by an earlier version of step 9 (21f789b's birth-time
     snapshot, a5f002a's slot table without trace, ecabe77's birth-time slot
     order) is upgraded in place to the
     same result as a stock package. Each old patcher comes from git history when
     the clone has it, otherwise its HalStorage.cpp layout is rebuilt from the
     pairs the current patcher undoes.
"""

import importlib.util
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
PATCHER = Path(__file__).with_name("patch_simulator_package.py")
OLD_COMMITS = ("ecabe77", "a5f002a", "21f789b")  # same order as OLD_FAT_ORDER_VERSIONS


def load(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def package_copy(stock: Path, base: Path, env: str) -> Path:
    target = base / ".pio" / "libdeps" / env / "simulator"
    shutil.copytree(stock, target)
    return target / "src"


def snapshot(src: Path) -> dict:
    return {p.relative_to(src): p.read_bytes() for p in sorted(src.rglob("*")) if p.is_file()}


def run_patcher(module, base: Path, env: str) -> None:
    module.ROOT = base
    module.patch_env(env)


def old_patcher_source(commit: str) -> str | None:
    result = subprocess.run(["git", "show", f"{commit}:test/integration/ci/patch_simulator_package.py"],
                            cwd=ROOT, capture_output=True, text=True)
    return result.stdout if result.returncode == 0 else None


def apply_old_layout(src: Path, marker: str, pairs) -> None:
    """Rebuild an old step 9 in HalStorage.cpp: its marker block and its replacements."""
    path = src / "HalStorage.cpp"
    text = path.read_text()
    for old, new in pairs:
        assert new in text, ("stock anchor missing", new[:60])
        text = text.replace(new, old, 1)
    anchor = "  bool isDir() const { return dir != nullptr; }\n"
    text = text.replace(anchor, marker + "  std::vector<std::string> fatOrder;\n" + anchor, 1)
    path.write_text(text)


def main() -> int:
    env = sys.argv[1] if len(sys.argv) > 1 else "eego-a4-simulator"
    stock = ROOT / ".pio" / "libdeps" / env / "simulator"
    if not (stock / "src" / "HalStorage.cpp").exists():
        raise SystemExit(f"{stock} missing; run `pio pkg install -e {env}` first")
    if "FAT-like" in (stock / "src" / "HalStorage.cpp").read_text():
        raise SystemExit(f"{stock} is already patched; run this test on a fresh install")
    current = load(PATCHER, "patcher_current")

    with tempfile.TemporaryDirectory(prefix="sim-patch-") as directory:
        base = Path(directory)

        once = base / "once"
        src = package_copy(stock, once, env)
        run_patcher(current, once, env)
        expected = snapshot(src)
        run_patcher(current, once, env)
        assert snapshot(src) == expected, "a second run changed the patched package"
        print("PASS: patching twice changes nothing")

        assert len(OLD_COMMITS) == len(current.OLD_FAT_ORDER_VERSIONS)
        for commit, (marker, pairs) in zip(OLD_COMMITS, current.OLD_FAT_ORDER_VERSIONS):
            upgraded = base / f"upgraded-{commit}"
            src = package_copy(stock, upgraded, env)
            old_source = old_patcher_source(commit)
            origin = None
            if old_source:
                # Same depth as in the repository: the module computes ROOT from its path.
                old_path = base / f"old-{commit}" / "test" / "integration" / "ci" / "patch_simulator_package.py"
                old_path.parent.mkdir(parents=True)
                old_path.write_text(old_source)
                try:
                    run_patcher(load(old_path, f"patcher_{commit}"), upgraded, env)
                    origin = f"{commit}'s patcher"
                except SystemExit as error:
                    # That patcher was written for an older package pin (df519ac): its other
                    # steps miss their anchors in this package. A pin change reinstalls the
                    # package, so that pair never meets in a build; rebuild its step 9 instead.
                    print(f"note: {commit}'s patcher does not run on this package ({error}); "
                          "rebuilding its step 9 layout")
                    shutil.rmtree(upgraded)
                    src = package_copy(stock, upgraded, env)
            if origin is None:
                run_patcher(current, upgraded, env)
                # Put the package back to stock for step 9, then lay out the old version.
                (src / "HalStorage.cpp").write_text((stock / "src" / "HalStorage.cpp").read_text())
                apply_old_layout(src, marker, pairs)
                origin = f"{commit}'s layout (rebuilt)"
            assert marker in (src / "HalStorage.cpp").read_text(), f"{origin} not applied"
            run_patcher(current, upgraded, env)
            assert snapshot(src) == expected, f"upgrading {origin} differs from a fresh patch"
            print(f"PASS: a package patched by {origin} upgrades to the current patch")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
