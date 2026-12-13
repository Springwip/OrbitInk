#!/usr/bin/env python3
"""Package the hyphenation packs, with their sources and notices, for SD installation."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

from package_hyphenation_sd import release_artifacts

ROOT = Path(__file__).resolve().parents[1]


def package(output: Path, version: str):
    entries = dict(release_artifacts())
    entries["README.md"] = (ROOT / "docs/languages.md").read_bytes()
    entries["manifest.json"] = (json.dumps({
        "firmware": version,
        "sha256": {name: hashlib.sha256(data).hexdigest() for name, data in sorted(entries.items())},
    }, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for name, data in sorted(entries.items()):
            info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            archive.writestr(info, data)
    print(f"Packaged {len(entries)} files: {output}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    package(args.output, args.version)
