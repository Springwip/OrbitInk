#!/usr/bin/env python3
"""The comparison of scripts/pagination_fingerprint.py reports every kind of change."""

import importlib.util
import io
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("pagination_fingerprint", ROOT / "scripts" / "pagination_fingerprint.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

HEADER = "\t".join(module.COLUMNS)


def row(spine, page, pages, layout, pixels, family=0):
    return f"{family}\t12\t0\t{spine}\t{page}\t{pages}\t10\t{layout}\t{pixels}"


def write(folder: Path, name: str, rows):
    folder.mkdir(parents=True, exist_ok=True)
    (folder / f"{name}.tsv").write_text("\n".join([HEADER, *rows]) + "\n")


def compare(before: Path, after: Path):
    output = io.StringIO()
    with redirect_stdout(output):
        code = module.main(["compare", str(before), str(after)])
    return code, output.getvalue()


def main():
    base = [row(0, 0, 2, "a", "1"), row(0, 1, 2, "b", "2"), row(1, 0, 1, "c", "3")]
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        write(root / "before", "book", base)

        write(root / "same", "book", base)
        code, text = compare(root / "before", root / "same")
        assert code == 0 and "identical" in text, text

        write(root / "pixels", "book", [base[0], row(0, 1, 2, "b", "9"), base[2]])
        code, text = compare(root / "before", root / "pixels")
        assert code == 1 and "1 page(s) with a different pixels only" in text and "0/12/0/0/1" in text, text

        write(root / "layout", "book", [row(0, 0, 2, "x", "1"), base[1], base[2]])
        code, text = compare(root / "before", root / "layout")
        assert code == 1 and "1 page(s) with a different layout" in text, text

        write(root / "reflow", "book", [base[0], base[1], row(0, 2, 3, "d", "4"), base[2]])
        code, text = compare(root / "before", root / "reflow")
        assert code == 1 and "spine 0: 2 -> 3" in text, text

        write(root / "missing", "other", base)
        code, text = compare(root / "before", root / "missing")
        assert code == 1 and "book: only in before" in text and "other: only in after" in text, text

        (root / "bad").mkdir()
        (root / "bad" / "book.tsv").write_text("family\tpages\n0\t1\n")
        try:
            compare(root / "before", root / "bad")
        except SystemExit as error:
            assert "unexpected columns" in str(error)
        else:
            raise AssertionError("a file with other columns was accepted")
    print("pagination fingerprint comparison: identical, pixels, layout, page count, missing book, bad file")


if __name__ == "__main__":
    sys.exit(main())
