#!/usr/bin/env python3
"""Checks how scripts/card_activity.py reads strace and holds the counts to their ceilings."""

import json
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))

import card_activity as ca  # noqa: E402

TRACE = """\
100 openat(AT_FDCWD</w>, "./fs_/.orbitink/state.json.tmp", O_RDWR|O_CREAT|O_TRUNC, 0666) = 4</w/fs_/.orbitink/state.json.tmp>
100 write(4</w/fs_/.orbitink/state.json.tmp>, ""..., 120) = 120
101 write(4</w/fs_/.orbitink/state.json.tmp>, ""...,  <unfinished ...>
100 read(5</w/fs_/books/a.epub>, ""..., 4096) = 512
101 <... write resumed>30) = 30
100 fsync(4</w/fs_/.orbitink/state.json.tmp>) = 0
100 rename("./fs_/.orbitink/state.json.tmp", "./fs_/.orbitink/state.json") = 0
100 unlink("./fs_/.orbitink/state.json.bak") = -1 ENOENT (No such file or directory)
100 openat(AT_FDCWD</w>, "./fs_/books/a.epub", O_RDONLY) = 5</w/fs_/books/a.epub>
100 openat(AT_FDCWD</w>, "./fs_/books", O_RDONLY|O_NONBLOCK|O_DIRECTORY) = 6</w/fs_/books>
100 openat(AT_FDCWD</w>, "./fs_/missing", O_RDONLY) = -1 ENOENT (No such file or directory)
100 write(1</w/log>, ""..., 900) = 900
"""


class CardActivityTest(unittest.TestCase):
    def test_counts_the_card_only(self):
        self.assertEqual(ca.count(TRACE.splitlines()), {
            "files_written": 1, "bytes_written": 150, "flushes": 1, "files_changed": 1,
            "files_read": 1, "bytes_read": 512})

    def test_ceilings(self):
        budget = json.loads(ca.BUDGET.read_text())
        self.assertEqual(set(budget), {"first opening", "reopening", "reading"})
        self.assertTrue(ca.compare(budget, budget)[0])
        for key in ca.MEASURES:
            measured = {**budget, "reading": {**budget["reading"], key: budget["reading"][key] + 1}}
            self.assertFalse(ca.compare(measured, budget)[0], key)


if __name__ == "__main__":
    unittest.main()
