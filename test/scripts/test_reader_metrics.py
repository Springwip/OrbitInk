import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from reader_metrics import samples, summary


class ReaderMetricsTest(unittest.TestCase):
    def test_page_timing_requires_complete_lines(self):
        groups = samples(["[123] ERS Page render ms: preview=0 fonts=3 draw=5 display=362 total=370",
                          "Page render ms: preview=1 fonts=7", "unrelated"])
        self.assertEqual(groups["page", "fonts", "ms"], [3])
        self.assertEqual(groups["page", "total", "ms"], [370])
        self.assertEqual(len(groups), 5)

    def test_separate_memory_pools_and_lifecycle_stages(self):
        groups = samples(["EPS reader enter: internal free=100 max=70; psram free=0 max=0 total=0",
                          "EPS reader exit after caches: internal free=99 max=60; psram free=800 max=500 total=900"])
        self.assertNotIn(("enter", "psram_free", "bytes"), groups)
        self.assertEqual(groups["enter", "internal_free", "bytes"], [100])
        self.assertEqual(groups["exit after caches", "psram_largest", "bytes"], [500])

    def test_nearest_rank_and_order(self):
        self.assertEqual(summary([4]), (1, 4, 4, 4, 4, 4, 4))
        self.assertEqual(summary(list(range(20, 0, -1))), (20, 1, 10.5, 19, 20, 20, 1))


if __name__ == "__main__":
    unittest.main()
