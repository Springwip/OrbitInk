import io
import sys
import unittest
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from reader_metrics import bundle_samples, journal_samples, samples, sections, summary, table, versions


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


# Lines as a published build writes them (A4 logs, 2026-12-26 and 27), shortened.
BUNDLE = """OrbitInk diagnostics (anonymized)

===== /.orbitink/diagnostics/report.txt =====
[firmware]
running_slot=app0 image_bytes=5378048 slot_bytes=6553600
[memory]
internal_free=101960 internal_min=72788 internal_largest=59380
[battery]
awake_seconds=932 awake_tenths_per_hour=-1 sleep_minutes=513 sleep_tenths_per_day=-1 wakes=17
===== /.orbitink/diagnostics/system.log =====
BOOT [189] [INF] [DIAG] Start 1.0.0-eego_a4 (e4d3541) on eego_a4, reset=SW, wake=RestartHome
NETW [11400] [INF] [WIFI] Connection poll: elapsed=4267ms status=3/CONNECTED rssi=-79
POWR [11500] [INF] [CLK] Starting NTP sync...
POWR [14000] [INF] [CLK] NTP confirmed (era 3, drift +0 s over 60 s since last sync)
NETW [16000] [INF] [HTTP] New TLS connection to books.example.org: first byte 2180 ms, request 2332 ms, one request
NETW [18000] [INF] [HTTP] New TLS connection to github.com: first byte 0 ms, request 1273 ms, one request
NETW [58000] [INF] [HTTP] Received 5378048 bytes in 40000 ms, of which 4000 ms writing to the SD card
NETW [59000] [INF] [HTTP] Received 2048 bytes in 5 ms, of which 1 ms writing to the SD card
===== /.orbitink/diagnostics/bench.csv =====
utc,version,git_sha,device,sd_write_kbps,sd_read_kbps
1798036774,1.0.0-eego_a4,e4d3541,eego_a4,1196,1729
===== /.orbitink/diagnostics/trace.log =====
[181] trace on for 30 min
[473] screen open Home
[2753] frame Home: enter=448 draw=73 refresh=1758 | sd=473 cover=0 net=0
[4610] input tap 460,743
[4613] screen open Settings
[5453] frame Settings 843 ms after tap: enter=35 draw=21 refresh=784 | sd=23 cover=0 net=0
[8944] frame Settings 1601 ms after long press: enter=0 draw=0 refresh=1502 | sd=31 cover=0 net=0
[12000] screen open EpubReader
[15000] frame EpubReader 2900 ms after tap: enter=700 draw=1500 refresh=600 | sd=400 cover=0 net=0 | book=650 unzip=210 layout=900 font=480
[90000] trace on for 30 min
[91000] frame Settings: enter=0 draw=0 refresh=1502 | sd=31 cover=0 net=0
"""


class DiagnosticsBundleTest(unittest.TestCase):
    def setUp(self):
        self.files = sections(BUNDLE.splitlines())
        self.groups = bundle_samples(self.files)

    def test_a_serial_log_is_not_a_bundle(self):
        self.assertEqual(sections(["[123] ERS Page render ms: preview=0"]), {})

    def test_versions_that_wrote_the_journal(self):
        self.assertEqual(versions(self.files), ["1.0.0-eego_a4"])

    def test_boot_opening_and_redraw_are_apart(self):
        self.assertEqual(self.groups["first frame Home", "since_start", "ms"], [2753])
        self.assertEqual(self.groups["open Settings", "after_input", "ms"], [843])
        self.assertEqual(self.groups["redraw Settings", "after_input", "ms"], [1601])
        # A trace turned on in a running session says nothing about the boot.
        self.assertNotIn(("first frame Settings", "since_start", "ms"), self.groups)

    def test_a_book_opening_is_broken_down(self):
        for part, ms in (("card", 400), ("book", 650), ("unzip", 210), ("layout", 900), ("font", 480)):
            self.assertEqual(self.groups["open EpubReader", part, "ms"], [ms])
        # Older firmware, and frames without book work, have no such group.
        self.assertNotIn(("open Settings", "layout", "ms"), self.groups)

    def test_network(self):
        self.assertEqual(self.groups["wifi", "join", "ms"], [4267])
        self.assertEqual(self.groups["wifi", "clock", "ms"], [2500])
        self.assertEqual(self.groups["tls server first", "first_byte", "ms"], [2180])
        self.assertEqual(self.groups["tls github.com next", "request", "ms"], [1273])
        self.assertNotIn(("tls github.com next", "first_byte", "ms"), self.groups)
        self.assertEqual(self.groups["download", "rate", "KB/s"], [131])
        self.assertEqual(self.groups["download", "card_share", "%"], [10])

    def test_tls_memory_keeps_protocols_apart_and_an_unknown_low_out(self):
        line = "NETW [16000] [INF] [HTTP] TLS memory: internal 100000/60000 before, 70000/40000 after, low {}, " \
               "psram 3000000/2990000, {}, SUITE"
        groups = defaultdict(list)
        journal_samples([line.format(55000, "TLSv1.3"), line.format("unknown", "TLSv1.2")], groups)
        self.assertEqual(groups["tls memory TLSv1.3", "internal_peak_use", "bytes"], [45000])
        self.assertEqual(groups["tls memory TLSv1.3", "internal_held", "bytes"], [30000])
        self.assertEqual(groups["tls memory TLSv1.3", "psram_held", "bytes"], [10000])
        self.assertEqual(groups["tls memory TLSv1.2", "internal_largest_after", "bytes"], [40000])
        self.assertNotIn(("tls memory TLSv1.2", "internal_peak_use", "bytes"), groups)

    def test_lines_of_the_1_2_0_counters(self):
        groups = defaultdict(list)
        journal_samples([
            "BOOT [900] [INF] [MEM] Memory guard next-chapter: refused, internal 41000/30000",
            "NETW [1000] [INF] [WIFI] Network session memory: internal 100000/60000 before, 98000/52000 after, "
            "psram 3000000/3000000",
            "SYST [2000] [INF] [DIAG] Restart memory: internal 90000/50000, low 41000, psram 3000000/2900000",
            "SYST [2100] [INF] [DIAG] SD writes: settings=2/9000/40/3 journal=5/800/9/5",
        ], groups)
        self.assertEqual(groups["memory guard next-chapter", "internal_free", "bytes"], [41000])
        self.assertEqual(groups["after wifi", "internal_largest_lost", "bytes"], [8000])
        self.assertEqual(groups["before a restart", "internal_low", "bytes"], [41000])
        self.assertEqual(groups["sd writes settings", "calls", "count"], [40])
        self.assertEqual(groups["sd writes journal", "syncs", "count"], [5])

    def test_report_leaves_out_what_the_firmware_does_not_know(self):
        self.assertEqual(self.groups["report", "internal_min", "bytes"], [72788])
        self.assertNotIn(("report", "awake_tenths_per_hour", "0.1 %/h"), self.groups)
        self.assertEqual(self.groups["benchmark", "sd_write_kbps", "KB/s"], [1196])

    def test_table_names_what_was_not_measured_and_no_private_host(self):
        out = io.StringIO()
        table([("before", self.groups), ("after", {("wifi", "join", "ms"): [3000, 4000]})], out)
        self.assertIn("| wifi | join | ms | 4,267 (n=1) | 3,500 (n=2) |", out.getvalue())
        self.assertIn("| wifi | clock | ms | 2,500 (n=1) | not measured |", out.getvalue())
        self.assertNotIn("example.org", out.getvalue())


if __name__ == "__main__":
    unittest.main()
