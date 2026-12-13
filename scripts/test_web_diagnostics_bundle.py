#!/usr/bin/env python3
"""Check the portal's "Download all diagnostics" and the fixed 4 MB journal on the simulator.

Run after: pio run -e eego-a4-simulator -j1

Two runs on a card whose settings still hold the journal level and size an older firmware
saved (errors only, 256 KB), with journal anonymization off:
- the bundle holds a new report, the three journals oldest first, the power and benchmark
  logs, and none of the personal data planted in them (it is always anonymized);
- the settings API no longer offers a journal level or size;
- a journal of 300 KB is not rotated (the old 256 KB choice would have rotated it), and one
  that reaches a third of 4 MB is.
"""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import urllib.error
import urllib.request


ROOT = Path(__file__).resolve().parents[1]
TOTAL_BYTES = 4 * 1024 * 1024  # lib/Diagnostics/DiagnosticsLog.h TOTAL_BYTES
PER_FILE = TOTAL_BYTES // 3
DIAG = ".crosspoint/diagnostics"
PRIVATE = ("192.168.1.20", "reader@example.org", "lecteur", "HomeNetwork")
PRIVATE_LINE = ("SYNC [1000] [INF] [BOSync] Sent to http://192.168.1.20:3000/api by user=lecteur "
                "(reader@example.org) over ssid=HomeNetwork\n")


def available_port() -> int:
    with socket.socket() as http, socket.socket() as websocket:
        http.bind(("127.0.0.1", 0))
        port = http.getsockname()[1]
        websocket.bind(("127.0.0.1", port + 1))
        return port


def filler(marker: str, size: int) -> str:
    line = f"SYS  [1] [INF] [MAIN] {marker} filler line\n"
    return marker + "\n" + line * ((size - len(marker) - 1) // len(line))


def run_card(program: Path, journal_size: int, check) -> None:
    with tempfile.TemporaryDirectory(prefix="orbitink-diag-") as temporary:
        root = Path(temporary)
        sd = root / "fs_"
        diag = sd / DIAG
        diag.mkdir(parents=True)
        (sd / ".crosspoint/crossink-settings.json").write_text(json.dumps(
            {"diagLogEnabled": 1, "diagAnonymize": 0, "diagLogLevel": 0, "diagLogSize": 0}))
        (diag / "system.2.log").write_text("JOURNAL-2\n" + PRIVATE_LINE)
        (diag / "system.1.log").write_text("JOURNAL-1\n" + PRIVATE_LINE)
        (diag / "system.log").write_text(filler("JOURNAL-0", journal_size))
        (diag / "power.csv").write_text("POWER\n")
        (diag / "bench.csv").write_text("BENCH\n")
        port = available_port()
        url = f"http://127.0.0.1:{port}"
        env = os.environ.copy()
        # Target 6 is FILE_TRANSFER, payload 2 its hotspot: the portal without UI timing.
        env.update(SDL_VIDEODRIVER="dummy", CROSSPOINT_SIM_SD=str(sd), CROSSPOINT_SIM_HTTP_PORT=str(port),
                   CROSSPOINT_SIM_SILENT_REBOOT_MAGIC=str(0xC1EAB007),
                   CROSSPOINT_SIM_SILENT_REBOOT_TARGET="6", CROSSPOINT_SIM_SILENT_REBOOT_PAYLOAD="2")
        env.pop("CROSSINK_SIMULATOR_SMOKE_TEST", None)
        env.pop("CROSSPOINT_SIM_INPUT_SCRIPT", None)
        log_path = root / "simulator.log"
        with log_path.open("w") as log:
            process = subprocess.Popen([str(program)], cwd=root, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                deadline = time.monotonic() + 45
                while True:
                    try:
                        with urllib.request.urlopen(url + "/", timeout=1) as response:
                            if response.status == 200:
                                break
                    except (OSError, urllib.error.URLError):
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise RuntimeError("Simulator web portal did not start")
                        time.sleep(0.1)
                check(url, diag)
            except BaseException:
                print(log_path.read_text()[-12000:])
                raise
            finally:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def bundle(url: str) -> str:
    request = urllib.request.Request(url + "/api/diagnostics/bundle", data=b"", method="POST")
    with urllib.request.urlopen(request, timeout=30) as response:
        assert response.status == 200, response.status
        target = json.loads(response.read())["file"]
    assert target == "/api/diagnostics/file?name=bundle", target
    with urllib.request.urlopen(url + target, timeout=30) as response:
        assert "orbitink-diagnostics.txt" in response.headers.get("Content-Disposition", "")
        return response.read().decode("utf-8", "replace")


def check_bundle_and_no_rotation(url: str, diag: Path) -> None:
    text = bundle(url)
    assert text.startswith("OrbitInk diagnostics (anonymized)"), text[:200]
    order = [text.index(f"===== /{DIAG}/{name} =====")
             for name in ("report.txt", "system.2.log", "system.1.log", "system.log", "power.csv", "bench.csv")]
    assert order == sorted(order), f"sections out of order: {order}"
    assert "OrbitInk diagnostic report (anonymized)" in text, "the bundle has no report"
    for marker in ("JOURNAL-2", "JOURNAL-1", "JOURNAL-0", "POWER", "BENCH"):
        assert marker in text, f"{marker} is missing from the bundle"
    leaked = [value for value in PRIVATE if value in text]
    assert not leaked, f"the bundle leaks {leaked}"
    print("PASS: one anonymized file with the report, the journals oldest first, power and benchmarks")

    with urllib.request.urlopen(url + "/api/settings", timeout=10) as response:
        keys = {entry.get("key") for entry in json.loads(response.read())}
    assert "diagLogEnabled" in keys, "the journal switch is missing from the settings API"
    assert not keys & {"diagLogLevel", "diagLogSize"}, "the settings API still offers a journal level or size"
    print("PASS: no journal level or size setting is left")

    assert (diag / "system.1.log").read_text().startswith("JOURNAL-1"), "a 300 KB journal was rotated"
    assert (diag / "system.log").read_text().startswith("JOURNAL-0"), "the journal was replaced"
    assert (diag / "system.log").stat().st_size > 300_000, "the journal did not grow"
    print("PASS: the 256 KB size an older firmware saved is ignored")


def check_rotation(url: str, diag: Path) -> None:
    bundle(url)
    assert (diag / "system.1.log").read_text().startswith("JOURNAL-0"), "a full third of 4 MB was not rotated"
    assert (diag / "system.2.log").read_text().startswith("JOURNAL-1"), "the older journal did not move down"
    assert not (diag / "system.log").read_text().startswith("JOURNAL-0"), "the new journal kept the old lines"
    print("PASS: the journal rotates at a third of 4 MB")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--program", type=Path, default=ROOT / ".pio/build/eego-a4-simulator/program")
    args = parser.parse_args()
    program = args.program.resolve()
    run_card(program, 300_000, check_bundle_and_no_rotation)
    run_card(program, PER_FILE - 64, check_rotation)
    print("4 diagnostics checks passed.")
