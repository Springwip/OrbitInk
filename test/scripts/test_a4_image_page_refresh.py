"""EEGO A4: which refreshes each reader step sends to the panel, on the real driver.

Builds test/a4_image_page_refresh against src/activities/reader/ImagePageRefresh.h (the
decisions the EPUB reader runs) and the pinned FreeInk SDK's A4 driver, patched as the A4
build patches it, with the SDK's recording bus extended to keep every refresh: its waveform,
its frame count and both planes. No panel is involved: this counts and compares what is
sent, not how the glass looks.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_a4_display_sequence as sequence  # noqa: E402
from test_sdk_patched_display import ROOT  # noqa: E402

TEST = ROOT / "test/a4_image_page_refresh/A4ImagePageRefreshTest.cpp"

BUS_EDITS = (
    ("  std::vector<uint8_t> commands, lut21, lut22, lut23, lut24;\n",
     "  std::vector<uint8_t> commands, lut21, lut22, lut23, lut24;\n"
     "  struct Refresh { std::vector<uint8_t> vcom, black, oldPlane, newPlane; };\n"
     "  std::vector<Refresh> log;\n  size_t bytes=0;\n"),
    ("      oldAtRefresh=oldPlane;\n",
     "      log.push_back({lut20s.empty() ? std::vector<uint8_t>{} : lut20s.back(), lut24, oldPlane, newPlane});\n"
     "      oldAtRefresh=oldPlane;\n"),
    ("  void fillPlane(uint8_t c, uint8_t value, uint16_t height, uint16_t widthBytes) {\n",
     "  void fillPlane(uint8_t c, uint8_t value, uint16_t height, uint16_t widthBytes) {\n"
     "    bytes+=size_t(height)*widthBytes;\n"),
    ("  void rawWriteBytes(const uint8_t* p, size_t n) {\n",
     "  void rawWriteBytes(const uint8_t* p, size_t n) {\n    bytes+=n;\n"),
)


def main():
    with tempfile.TemporaryDirectory(prefix="sdk-a4-image-") as directory:
        host = sequence.prepare(Path(directory))
        runner_path = host / "run_a4_sequence.py"
        runner = runner_path.read_text()
        for old, new in BUS_EDITS:
            runner = sequence.replace_once(runner, old, new, "run_uc8279c_a4.py bus")
        runner = sequence.replace_once(runner, repr(str(sequence.SEQUENCE_TEST)), repr(str(TEST)), "test source")
        runner = sequence.replace_once(runner, '"-std=c++17", "-Wall", "-Wextra"',
                                       f'"-std=c++17", "-Wall", "-Wextra", "-I{ROOT / "test/a4_image_page_refresh/stubs"}",'
                                       f' "-I{ROOT / "src/activities/reader"}"', "include path")
        runner_path.write_text(runner)
        result = sequence.run(host)
        sys.stdout.write(result.stdout)
        if result.returncode != 0:
            sys.stderr.write(result.stderr)
            raise SystemExit("FAIL: A4 image page refreshes")
    print("PASS: A4 image page refreshes")


if __name__ == "__main__":
    main()
