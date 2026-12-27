#!/usr/bin/env python3
"""Checks scripts/check_firmware_budget.py: both ceilings bite, and a large gain is claimed."""

import contextlib
import io
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
sys.path.insert(0, str(ROOT / "test" / "scripts"))

import check_firmware_budget as cfb  # noqa: E402
from test_firmware_resource_report import build_elf  # noqa: E402

BUDGET = {"image_bytes": 100_000, "static_ram_bytes": 10_000}


class FirmwareBudgetTest(unittest.TestCase):
    def test_each_ceiling(self):
        self.assertTrue(cfb.compare("a4", dict(BUDGET), BUDGET)[0])
        for name in BUDGET:
            accepted, lines = cfb.compare("a4", {**BUDGET, name: BUDGET[name] + 1}, BUDGET)
            self.assertFalse(accepted, name)
            self.assertIn("over by 1", "\n".join(lines))

    def test_a_large_gain_asks_for_a_lower_ceiling(self):
        accepted, lines = cfb.compare("a4", {**BUDGET, "image_bytes": 100_000 - 16 * 1024}, BUDGET)
        self.assertTrue(accepted)
        self.assertIn("lower the ceiling", "\n".join(lines))

    def test_reads_the_build_folder(self):
        with tempfile.TemporaryDirectory() as tmp:
            build = Path(tmp)
            build_elf(str(build / "firmware.elf"))
            (build / "firmware.bin").write_bytes(b"\xe9" * 1234)
            measured = cfb.measure(build)
            self.assertEqual(measured["image_bytes"], 1234)
            self.assertGreater(measured["static_ram_bytes"], 0)
            budget = build / "budget.json"
            budget.write_text(json.dumps({"a4": {**measured, "image_bytes": 1233}}))
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(cfb.main(["a4", tmp, "--budget", str(budget)]), 1)

    def test_every_published_reader_has_a_budget(self):
        built = re.search(r"environment: \[(.*)\]", (ROOT / ".github/workflows/ci.yml").read_text()).group(1)
        readers = {name.strip() for name in built.split(",")} - {"eego_a4-debug"}
        budgets = json.loads(cfb.BUDGET.read_text())
        self.assertEqual(set(budgets), readers)
        for budget in budgets.values():
            self.assertEqual(set(budget), set(cfb.MEASURES))


if __name__ == "__main__":
    unittest.main()
