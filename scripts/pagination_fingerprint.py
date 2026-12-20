#!/usr/bin/env python3
"""Pagination and rendering fingerprints of an EPUB corpus, and their comparison (beta.5 O-09).

`run` lays out every page of each EPUB of the corpus in the simulator (built-in reader
families, 12 and 16 pt, portrait and landscape) and writes one TSV per book: page counts,
a hash of each laid-out page (elements, positions, text, styles) and a hash of its pixels.
`compare` reads the TSV folders of two commits and lists what changed: page counts per
section, pages whose layout changed, pages whose pixels changed with the same layout.

    python3 scripts/pagination_fingerprint.py run --out /tmp/fp-before   # simulator of commit A
    python3 scripts/pagination_fingerprint.py run --out /tmp/fp-after    # simulator of commit B
    python3 scripts/pagination_fingerprint.py compare /tmp/fp-before /tmp/fp-after

`compare` exits 1 when anything differs, so an optimisation of the parser, the layout or
the fonts that claims "no visible change" can be held to it. Build the simulator first
(`pio run -e eego-a4-simulator`); `run` does not build.
"""

from __future__ import annotations

import argparse
import csv
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_CORPUS = ROOT / "test" / "epubs"
COLUMNS = ["family", "points", "orientation", "spine", "page", "pages", "elements", "layout", "pixels"]


def run(args: argparse.Namespace) -> int:
    books = [Path(book) for book in args.books] if args.books else sorted(DEFAULT_CORPUS.glob("*.epub"))
    if not books:
        print("No EPUB in the corpus", file=sys.stderr)
        return 2
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    failed = []
    for book in books:
        target = out / f"{book.stem}.tsv"
        command = [sys.executable, str(ROOT / "scripts" / "run_simulator_smoke_test.py"), "--env", args.env,
                   "--no-build", "--book", str(book.resolve()), "--pagination-fingerprint", str(target),
                   "--timeout", str(args.timeout)]
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        if result.returncode != 0 or not target.exists():
            failed.append(book.name)
            print(f"FAIL {book.name}\n{result.stdout[-2000:]}{result.stderr[-2000:]}", file=sys.stderr)
            continue
        rows = sum(1 for _ in target.open()) - 1
        print(f"{book.name}: {rows} pages")
    if failed:
        print(f"{len(failed)} book(s) failed: {', '.join(failed)}", file=sys.stderr)
        return 1
    return 0


def read_folder(folder: Path) -> dict[str, list[dict[str, str]]]:
    books = {}
    for path in sorted(folder.glob("*.tsv")):
        with path.open(newline="") as handle:
            reader = csv.DictReader(handle, delimiter="\t")
            if reader.fieldnames != COLUMNS:
                raise SystemExit(f"{path}: unexpected columns {reader.fieldnames}")
            books[path.stem] = list(reader)
    return books


def compare_books(before: list[dict[str, str]], after: list[dict[str, str]]) -> list[str]:
    """Differences between the fingerprints of one book, as readable lines."""
    lines = []

    def sections(rows):
        result = {}
        for row in rows:
            result[(row["family"], row["points"], row["orientation"], row["spine"])] = int(row["pages"])
        return result

    def pages(rows):
        return {(row["family"], row["points"], row["orientation"], row["spine"], row["page"]): row for row in rows}

    before_sections, after_sections = sections(before), sections(after)
    for key in sorted(set(before_sections) | set(after_sections)):
        old, new = before_sections.get(key), after_sections.get(key)
        if old != new:
            family, points, orientation, spine = key
            lines.append(f"pages family {family} {points} pt orientation {orientation} spine {spine}: {old} -> {new}")

    before_pages, after_pages = pages(before), pages(after)
    counts = defaultdict(int)
    examples = defaultdict(list)
    for key in sorted(set(before_pages) & set(after_pages)):
        old, new = before_pages[key], after_pages[key]
        if old["layout"] != new["layout"]:
            kind = "layout"
        elif old["pixels"] != new["pixels"]:
            kind = "pixels only"
        else:
            continue
        counts[kind] += 1
        if len(examples[kind]) < 5:
            examples[kind].append("/".join(key))
    for kind in ("layout", "pixels only"):
        if counts[kind]:
            lines.append(f"{counts[kind]} page(s) with a different {kind}, e.g. family/pt/orientation/spine/page "
                         + ", ".join(examples[kind]))
    return lines


def compare(args: argparse.Namespace) -> int:
    before, after = read_folder(Path(args.before)), read_folder(Path(args.after))
    if not before or not after:
        print("A folder holds no fingerprint", file=sys.stderr)
        return 2
    differences = 0
    for book in sorted(set(before) | set(after)):
        if book not in before or book not in after:
            print(f"{book}: only in {'after' if book in after else 'before'}")
            differences += 1
            continue
        lines = compare_books(before[book], after[book])
        if lines:
            differences += 1
            print(f"{book}:")
            for line in lines:
                print(f"  {line}")
    total = sum(len(rows) for rows in after.values())
    print(f"{len(after)} book(s), {total} page(s): " + ("identical" if not differences else
                                                        f"{differences} book(s) differ"))
    return 1 if differences else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    run_parser = commands.add_parser("run", help="fingerprint a corpus with the built simulator")
    run_parser.add_argument("--out", required=True, help="folder for the per-book TSV files")
    run_parser.add_argument("--env", default="eego-a4-simulator")
    run_parser.add_argument("--timeout", type=int, default=600, help="seconds per book")
    run_parser.add_argument("books", nargs="*", help=f"EPUB files (default: {DEFAULT_CORPUS.relative_to(ROOT)}/*.epub)")
    compare_parser = commands.add_parser("compare", help="compare two fingerprint folders")
    compare_parser.add_argument("before")
    compare_parser.add_argument("after")
    args = parser.parse_args(argv)
    return run(args) if args.command == "run" else compare(args)


if __name__ == "__main__":
    sys.exit(main())
