#!/usr/bin/env python3
"""Checks scripts/complexity_report.py on a throwaway Git repository.

Each case is built so that it must land in exactly one group: a function that
grows past the thresholds is "worse", a new complex function is "new", a complex
function moved verbatim to another file is "moved" (not new), and a large file
that grows is listed.
"""

import os
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import complexity_report as cr  # noqa: E402


def branchy(name: str, count: int) -> str:
    body = "\n".join(f"  if (v == {i}) return {i};" for i in range(count))
    return f"int {name}(int v) {{\n{body}\n  return -1;\n}}\n"


class ComplexityReportTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = self.tmp.name
        self.git("init", "-q")
        self.git("config", "user.email", "test@example.invalid")
        self.git("config", "user.name", "test")

    def tearDown(self):
        self.tmp.cleanup()

    def git(self, *args):
        subprocess.run(["git", "-C", self.repo, *args], check=True, capture_output=True)

    def write(self, path, text):
        full = os.path.join(self.repo, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="utf-8") as handle:
            handle.write(text)

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "x")
        return subprocess.run(
            ["git", "-C", self.repo, "rev-parse", "HEAD"], check=True, capture_output=True, text=True
        ).stdout.strip()

    def report(self, base, head=None):
        return cr.build_report(self.repo, base, head, cr.Thresholds())

    def test_groups(self):
        self.write("src/a.cpp", branchy("grows", 10) + branchy("historic", 20))
        self.write("src/big.cpp", "int x;\n" * 1600)
        self.write("docs/readme.cpp", branchy("ignored", 30))
        base = self.commit()

        self.write("src/a.cpp", branchy("grows", 20))
        self.write("src/moved/b.cpp", branchy("historic", 20) + branchy("fresh", 18))
        self.write("src/big.cpp", "int x;\n" * 1601)
        self.write("docs/readme.cpp", branchy("ignored", 40))
        head = self.commit()

        r = self.report(base, head)
        self.assertEqual([f.name for f in r.new], ["fresh"])
        self.assertEqual([n.name for _, n in r.worse], ["grows"])  # crossed the threshold: worse, not new
        self.assertEqual([(o.path, n.path, n.name) for o, n in r.moved], [("src/a.cpp", "src/moved/b.cpp", "historic")])
        self.assertEqual([p for p, _, _ in r.files], ["src/big.cpp"])
        self.assertEqual(r.touched, 3)

    def test_worse_and_better(self):
        self.write("lib/x/x.cpp", branchy("up", 16) + branchy("down", 30))
        base = self.commit()
        self.write("lib/x/x.cpp", branchy("up", 17) + branchy("down", 20))
        head = self.commit()
        r = self.report(base, head)
        self.assertEqual([n.name for _, n in r.worse], ["up"])
        self.assertEqual([n.name for _, n in r.better], ["down"])
        self.assertEqual(r.new, [])

    def test_adapted_move(self):
        # Moved into a namespace with a renamed dependency: same short name, no metric worse.
        self.write("src/r.cpp", branchy("locate", 20) + branchy("drifts", 20))
        base = self.commit()
        self.write("src/r.cpp", "int keep() { return 0; }\n")
        adapted = branchy("locate", 20).replace("int locate(int v)", "inline int locate(int v, int dep)")
        self.write("src/n/l.h", "namespace L {\n" + adapted + branchy("drifts", 21) + "}\n")
        r = self.report(base, self.commit())
        self.assertEqual([(o.path, n.name) for o, n in r.adapted], [("src/r.cpp", "L::locate")])
        self.assertEqual([n.name for n in r.new], ["L::drifts"])  # grew while moving: not a plain move
        self.assertEqual(r.moved, [])

    def test_generated_files_are_ignored(self):
        self.write("src/network/html/Page.generated.h", "")
        base = self.commit()
        self.write("src/network/html/Page.generated.h", branchy("gen", 40))
        r = self.report(base, self.commit())
        self.assertEqual(r.touched, 0)

    def test_working_tree_head_and_fail_flag(self):
        self.write("src/a.cpp", branchy("old", 20))
        base = self.commit()
        argv = ["--repo", self.repo, "--base", base]
        # Already above a threshold and now worse: reported, not refused.
        self.write("src/a.cpp", branchy("old", 25))
        self.assertEqual(cr.main(argv + ["--fail-on-new"]), 0)
        self.write("src/a.cpp", branchy("old", 25) + branchy("added", 20))
        self.assertEqual(cr.main(argv), 0)
        self.assertEqual(cr.main(argv + ["--fail-on-new"]), 1)


if __name__ == "__main__":
    unittest.main()
