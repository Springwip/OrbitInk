#!/usr/bin/env python3
"""Boot the simulator on the card layouts of older firmwares (beta.3 n° 1, lot C).

The simulator's card is a host folder: this checks the wiring (the migration runs at boot,
before anything writes, and the app then reads the moved files), not cuts, which
test/scripts/test_storage_migration_sdfat.py proves on the real SdFat.

Cases:
  crossink  /.crosspoint + /.crossink + /.crossink-stats-backup -> one /.orbitink; the
            settings written by the old firmware are the ones loaded; a second boot
            changes nothing
  resumed   a cut after the rename: /.orbitink holds a "started" journal and /.crossink is
            still there -> finished
  conflict  /.crossink/sync.log while /.orbitink/sync.log exists -> both kept, reported
  fresh     an empty card -> /.orbitink with a done journal
  journal   (PWR-1) the old firmware had the Diagnostics journal on: after the migration and
            a second boot that writes the journal, no /.crosspoint or /.crossink comes back
            and the journal is in /.orbitink/diagnostics (the battery rows, power.csv, are
            firmware-only; their path comes from the same macro and the guard
            scripts/check_storage_paths.py now reads platformio.ini)
  crashloop (BOOT-1) two boots that die inside the migration, then the third shows the
            data-folder error without trying again and changes nothing; the boot after
            it tries again and migrates

Usage: python3 scripts/run_storage_migration_smoke_test.py [--env eego-a4-simulator]
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
import zlib

ROOT = Path(__file__).resolve().parents[1]
DATA, OLD, EXTRA, BACKUPS = ".orbitink", ".crosspoint", ".crossink", ".crossink-stats-backup"


def boot(program, card, extra_env=None, settle=3):
    """Starts the simulator on `card`, waits for the migration's log line, stops it."""
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", **(extra_env or {}))
    env.pop("CROSSPOINT_SIM_SD", None)  # the card is ./fs_ in the working directory
    env["CROSSINK_SIM_FROZEN_UTC"] = "1797325200"  # 15 December 2026 (winter), as the time-zone smoke
    log_path = card / "boot.log"
    with open(log_path, "w") as log:
        process = subprocess.Popen([str(program)], cwd=card, env=env, stdout=log, stderr=subprocess.STDOUT)
        deadline = time.time() + 60
        try:
            while time.time() < deadline:
                text = log_path.read_text(errors="replace")
                if "[MIGR]" in text:
                    time.sleep(settle)  # let the app load its settings and reach Home
                    break
                if process.poll() is not None:
                    break
                time.sleep(0.2)
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
    text = log_path.read_text(errors="replace")
    lines = [line for line in text.splitlines() if "[MIGR]" in line]
    assert lines, "no migration line in the boot log:\n" + text[-4000:]
    return lines


def journal(fs):
    record = (fs / DATA / "migration.txt").read_bytes()
    assert len(record) == 256, len(record)
    return record.decode()


def check_crossink(program, card):
    fs = card / "fs_"
    (fs / OLD / "epub_1").mkdir(parents=True)
    (fs / OLD / "epub_1" / "book.bin").write_bytes(b"cache")
    (fs / OLD / "crossink-settings.json").write_text(json.dumps({"clockUtcOffsetQ": 52}))
    (fs / OLD / "wifi.json").write_text(json.dumps({"credentials": [{"ssid": "home", "password": "secret"}]}))
    (fs / EXTRA / "hyphenation").mkdir(parents=True)
    (fs / EXTRA / "hyphenation" / "hyph-de.cphyph").write_bytes(b"pack")
    (fs / EXTRA / "sync.log").write_text("old sync line\n")
    (fs / EXTRA / "server.txt").write_text("server note\n")
    (fs / BACKUPS).mkdir()
    (fs / BACKUPS / "stats-1.bin").write_bytes(b"backup")
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    for gone in (OLD, EXTRA, BACKUPS):
        assert not (fs / gone).exists(), f"/{gone} is still there"
    assert (fs / DATA / "epub_1" / "book.bin").read_bytes() == b"cache"
    assert (fs / DATA / "hyphenation" / "hyph-de.cphyph").read_bytes() == b"pack"
    assert (fs / DATA / "sync.log").read_text().startswith("old sync line")
    assert (fs / DATA / "server.txt").read_text() == "server note\n"
    assert (fs / DATA / "stats-backup" / "stats-1.bin").read_bytes() == b"backup"
    assert json.loads((fs / DATA / "wifi.json").read_text())["credentials"][0]["ssid"] == "home"
    # The old firmware's settings are the ones the app loaded: their UTC+1 offset without a
    # time zone (beta.2) became Central Europe, saved back into the moved file.
    settings = json.loads((fs / DATA / "crossink-settings.json").read_text())
    assert settings.get("clockTimeZone") == 3, settings
    assert journal(fs).startswith("state=done\n"), journal(fs)
    # Second boot: nothing to do, nothing rewritten.
    before = (fs / DATA / "migration.txt").stat().st_mtime_ns
    lines = boot(program, card)
    assert any("Data folder: already done" in line for line in lines), lines
    assert (fs / DATA / "migration.txt").stat().st_mtime_ns == before
    assert not (fs / OLD).exists()


def check_resumed(program, card):
    fs = card / "fs_"
    (fs / DATA).mkdir(parents=True)
    (fs / DATA / "state.json").write_text("{}")
    body = "state=started\nversion=0.1.0-beta.3\nconflicts=\n".ljust(238)
    (fs / DATA / "migration.txt").write_text(body + f"\ncrc={zlib.crc32(body.encode()):08x}\nend\n")
    (fs / EXTRA).mkdir()
    (fs / EXTRA / "server.txt").write_text("note\n")
    lines = boot(program, card)
    assert any("Data folder:" in line and "already done" not in line for line in lines), lines
    assert (fs / DATA / "server.txt").read_text() == "note\n"
    assert not (fs / EXTRA).exists()
    assert journal(fs).startswith("state=done\n"), journal(fs)


def check_conflict(program, card):
    fs = card / "fs_"
    (fs / OLD).mkdir(parents=True)
    (fs / OLD / "sync.log").write_text("kept in the data folder\n")
    (fs / EXTRA).mkdir()
    (fs / EXTRA / "sync.log").write_text("left in place\n")
    lines = boot(program, card)
    assert any("left in place" in line and "sync.log" in line for line in lines), lines
    assert (fs / DATA / "sync.log").read_text().startswith("kept in the data folder")
    assert (fs / EXTRA / "sync.log").read_text() == "left in place\n"
    assert "conflicts=sync.log\n" in journal(fs), journal(fs)


def check_fresh(program, card):
    lines = boot(program, card)
    assert any("Data folder: new data folder" in line for line in lines), lines
    assert journal(card / "fs_").startswith("state=done\n")


def check_journal(program, card):
    fs = card / "fs_"
    (fs / OLD).mkdir(parents=True)
    (fs / OLD / "crossink-settings.json").write_text(json.dumps({"diagLogEnabled": 1}))
    (fs / OLD / "diagnostics").mkdir()
    (fs / OLD / "diagnostics" / "system.log").write_text("old journal line\n")
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    lines = boot(program, card, settle=35)  # the journal writes its buffer every 30 s
    assert any("Data folder: already done" in line for line in lines), lines
    for gone in (OLD, EXTRA):
        assert not (fs / gone).exists(), f"/{gone} came back: {sorted(p.name for p in (fs / gone).rglob('*'))}"
    assert not (fs / DATA / "legacy").exists(), "an old folder was recreated and archived"
    system_log = (fs / DATA / "diagnostics" / "system.log").read_text(errors="replace")
    assert system_log.startswith("old journal line"), system_log[:200]
    assert len(system_log.splitlines()) > 1, "the journal of the second boot is not in the moved file"


def check_crashloop(program, card):
    fs = card / "fs_"
    (fs / OLD).mkdir(parents=True)
    (fs / OLD / "state.json").write_text("{}")
    attempts = {"CROSSINK_SIM_BOOT_ATTEMPTS_FILE": str(card / "boot-attempts.bin")}
    for crash in (1, 2):
        lines = boot(program, card, dict(attempts, CROSSINK_SIM_MIGRATION_CRASH="1"))
        assert any("Simulated crash inside the migration" in line for line in lines), (crash, lines)
        assert (fs / OLD / "state.json").exists()
    lines = boot(program, card, attempts)
    assert any("not starting it again" in line for line in lines), lines
    assert not any(f"Data folder: {outcome}" in line for line in lines
                   for outcome in ("migrated", "already done", "new data folder")), lines
    assert (fs / OLD / "state.json").exists() and not (fs / DATA).exists(), "the third boot touched the card"
    lines = boot(program, card, attempts)
    assert any("Data folder: migrated" in line for line in lines), lines
    assert (fs / DATA / "state.json").exists() and not (fs / OLD).exists()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", default="eego-a4-simulator")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"
    for name, check in (("crossink", check_crossink), ("resumed", check_resumed), ("conflict", check_conflict),
                        ("fresh", check_fresh), ("journal", check_journal), ("crashloop", check_crashloop)):
        with tempfile.TemporaryDirectory(prefix=f"orbitink-migration-{name}-") as tmp:
            card = Path(tmp)
            (card / "fs_").mkdir()
            check(program, card)
            print(f"PASS {args.env} {name}", flush=True)


if __name__ == "__main__":
    main()
