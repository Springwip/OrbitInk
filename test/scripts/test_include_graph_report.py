#!/usr/bin/env python3
"""Checks scripts/include_graph_report.py on a small source tree.

The tree holds one library that includes application code (which must make the
library and the application one module cycle), one clean library, and two
headers that include each other.
"""

import os
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))

import include_graph_report as igr  # noqa: E402


class IncludeGraphReportTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def write(self, path, text):
        full = os.path.join(self.root, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="utf-8") as handle:
            handle.write(text)

    def tree(self, lib_includes_app: bool):
        self.write("lib/Clean/Clean.h", "#pragma once\n")
        self.write("lib/Font/Font.cpp", '#include "Font.h"\n' + ('#include "../../src/Step.h"\n' if lib_includes_app else ""))
        self.write("lib/Font/Font.h", "#pragma once\n")
        self.write("src/Step.h", "#pragma once\n#include \"util/A.h\"\n")
        self.write("src/util/Use.cpp", "#include <Font.h>\n#include <Clean.h>\n")
        self.write("src/util/A.h", '#include "B.h"\n')
        self.write("src/util/B.h", '#include "A.h"\n')
        self.write("src/simulator/Ignored.cpp", '#include "../../lib/Font/Font.h"\n')

    def test_library_including_the_application(self):
        self.tree(lib_includes_app=True)
        files, lib_to_src, modules, file_cycles = igr.analyse(self.root)
        self.assertNotIn("src/simulator/Ignored.cpp", files)
        self.assertEqual(lib_to_src, [("lib/Font/Font.cpp", "src/Step.h")])
        self.assertEqual(modules, [["lib/Font", "src/(root)", "src/util"]])
        self.assertEqual(file_cycles, [["src/util/A.h", "src/util/B.h"]])
        self.assertEqual(igr.main(["--root", self.root, "--max-lib-to-src", "1"]), 0)
        self.assertEqual(igr.main(["--root", self.root, "--max-lib-to-src", "0"]), 1)

    def test_clean_tree(self):
        self.tree(lib_includes_app=False)
        _, lib_to_src, modules, _ = igr.analyse(self.root)
        self.assertEqual(lib_to_src, [])
        self.assertEqual(modules, [])


if __name__ == "__main__":
    unittest.main()
