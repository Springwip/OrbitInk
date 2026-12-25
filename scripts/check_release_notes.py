#!/usr/bin/env python3
"""Check that the release notes built into the firmware describe the version being built.

The reader shows src/ReleaseNotes.cpp under the installed version number. Nothing ties the two
together, so the notes of 0.1.0-beta.2 stayed on screen up to 2.1.0-beta.6.

  check_release_notes.py                      the notes are not older than platformio.ini
  check_release_notes.py --release X.Y.Z[-…]  the notes are the ones of that release

A final X.Y.Z ships the commit of its release candidate, so it accepts the notes of X.Y.Z-rc.N.
The first numbering (0.y.z and the 2.1.0 pre-releases) comes before 1.0.0-rc.1, as in
src/network/FirmwareVersion.cpp.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.compile(r"(\d+)\.(\d+)\.(\d+)(?:-(alpha|beta|rc)\.(\d+))?")
RANK = {"alpha": 0, "beta": 1, "rc": 2, None: 3}


def parse(version: str) -> tuple[int, int, int, int, int, int]:
    match = VERSION.fullmatch(version)
    if not match:
        raise ValueError(f"'{version}' is not X.Y.Z or X.Y.Z-(alpha|beta|rc).N")
    major, minor, patch, channel, number = match.groups()
    first = major == "0" or ((major, minor, patch) == ("2", "1", "0") and channel is not None)
    return int(not first), int(major), int(minor), int(patch), RANK[channel], int(number or 0)


def notes_version(root: Path) -> str:
    header = (root / "src/ReleaseNotes.h").read_text(encoding="utf-8")
    match = re.search(r'RELEASE_NOTES_VERSION\[\] = "([^"]+)"', header)
    if not match:
        raise ValueError("RELEASE_NOTES_VERSION is missing from src/ReleaseNotes.h")
    return match.group(1)


def project_version(root: Path) -> str:
    config = (root / "platformio.ini").read_text(encoding="utf-8")
    match = re.search(r"^\[orbitink\]$.*?^version = (\S+)$", config, re.MULTILINE | re.DOTALL)
    if not match:
        raise ValueError("version is missing from [orbitink] in platformio.ini")
    return match.group(1)


def problem(notes: str, project: str, release: str | None) -> str | None:
    """What is wrong with the notes, or None."""
    described = parse(notes)
    if release is None:
        built = parse(project)
        if described < built and not final_of_candidate(described, built):
            return f"the notes describe {notes}, older than {project} in platformio.ini"
        return None
    built = parse(release)
    if described != built and not final_of_candidate(described, built):
        return f"the notes describe {notes}, not {release}"
    return None


def final_of_candidate(described: tuple[int, ...], built: tuple[int, ...]) -> bool:
    return built[4] == RANK[None] and described[4] == RANK["rc"] and described[1:4] == built[1:4]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--release", help="the version about to be released")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    try:
        notes = notes_version(args.root)
        error = problem(notes, project_version(args.root), args.release)
    except ValueError as invalid:
        error = str(invalid)
    if error:
        print(f"Release notes: {error}.", file=sys.stderr)
        print("Rewrite the notes (src/ReleaseNotes.cpp and STR_NOTES_* in lib/I18n/translations), then set "
              "RELEASE_NOTES_VERSION and bump RELEASE_NOTES_REVISION in src/ReleaseNotes.h.", file=sys.stderr)
        return 1
    print(f"Release notes: {notes}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
