#!/usr/bin/env python3
"""Check that each simulator builds the same app capabilities as its device.

A capability compiled out of a simulator (ORBITINK_APP_CAP_*) is never exercised by
the smoke and integration tests, although the device ships it: KOReader Sync was missing
from both simulators until 0.1.0-beta.2. The model flags (FREEINK_DEVICE_*,
ORBITINK_DEVICE_*) must match too: the 4 Plus simulator was compiled as an A4 as well up to
2.1.0-beta.8, and drew its screens with the A4's margins. Hardware capabilities that a desktop
simulator cannot have are listed in HARDWARE_ONLY and may differ.
"""
import configparser
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PAIRS = {"eego_a4": "eego-a4-simulator", "metalio_eink4plus": "metalio-4plus-simulator"}
HARDWARE_ONLY: set[str] = set()
CAP = re.compile(r"-D(ORBITINK_APP_CAP_\w+)(?:=(\S+))?")
MODEL = re.compile(r"-D((?:FREEINK|ORBITINK)_DEVICE_\w+)(?:=(\S+))?")
REF = re.compile(r"\$\{([\w.-]+)\.(\w+)\}")


def load() -> configparser.ConfigParser:
    config = configparser.ConfigParser(interpolation=None, strict=False)
    config.read(ROOT / "platformio.ini")
    return config


def section_of(config: configparser.ConfigParser, name: str) -> str:
    return f"env:{name}" if config.has_section(f"env:{name}") else name


def option(config, name: str, key: str, depth: int = 0) -> str:
    """An option with ${section.key} references and `extends` resolved."""
    if depth > 20:
        raise RuntimeError(f"reference loop at {name}.{key}")
    section = section_of(config, name)
    if config.has_option(section, key):
        raw = config.get(section, key)
    elif config.has_option(section, "extends"):
        raw = option(config, config.get(section, "extends").strip(), key, depth + 1)
    else:
        return ""
    return REF.sub(lambda m: option(config, m.group(1), m.group(2), depth + 1), raw)


def flags(config, env: str, pattern: re.Pattern) -> dict[str, str]:
    found = {}
    for line in option(config, env, "build_flags").splitlines():
        line = line.split(";", 1)[0]
        for match in pattern.finditer(line):
            found[match.group(1)] = match.group(2) or "1"
    return found


def main() -> int:
    config = load()
    failures = []
    for device, simulator in PAIRS.items():
        expected, actual = flags(config, device, CAP), flags(config, simulator, CAP)
        for name in sorted((set(expected) | set(actual)) - HARDWARE_ONLY):
            if expected.get(name, "0") != actual.get(name, "0"):
                failures.append(f"{simulator}: {name}={actual.get(name, 'unset')}, "
                                f"{device} has {expected.get(name, 'unset')}")
        expected, actual = flags(config, device, MODEL), flags(config, simulator, MODEL)
        if expected != actual or sum(name.startswith("FREEINK_") for name in actual) != 1:
            failures.append(f"{simulator}: compiled for {sorted(actual)}, {device} for {sorted(expected)}")
    for failure in failures:
        print(f"ERROR: {failure}")
    if not failures:
        print(f"Simulator capabilities and models match their devices ({', '.join(PAIRS.values())}).")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
