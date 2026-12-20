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
  crosspoint (lot D) a CrossPoint card, /.crosspoint alone: migrated, and no /.crossink
            or stats-backup folder is made up
  readonly  (lot D) a card that refuses every write: the data-folder error, nothing changed
            (needs a non-root user: root writes through the permission bits)
  usb-flash (REV-t, lot D) a migrated CrossInk card, then Diagnostics' "prepare an older
            version" in the running app: every item is back where the older firmware reads
            it, nothing writes a new data folder in the next 35 s (the journal was on), and
            the next boot of this firmware migrates it all again
  cancelled-install (REV-t) an older image about to become the boot image gets the old
            layout, and the data folder comes back when the switch fails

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


def boot(program, card, extra_env=None, settle=None, until="[MIGR]"):
    """Starts the simulator on `card`, waits for `until` in its log (the migration's line by
    default), then waits for Home or the full explicit observation window."""
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", **(extra_env or {}))
    env.pop("CROSSPOINT_SIM_SD", None)  # the card is ./fs_ in the working directory
    env["ORBITINK_SIM_FROZEN_UTC"] = "1797325200"  # 15 December 2026 (winter), as the time-zone smoke
    log_path = card / "boot.log"
    with open(log_path, "w") as log:
        process = subprocess.Popen([str(program)], cwd=card, env=env, stdout=log, stderr=subprocess.STDOUT)
        deadline = time.monotonic() + 60
        observed = None
        try:
            while True:
                text = log_path.read_text(errors="replace")
                now = time.monotonic()
                if observed is None and until in text:
                    observed = now
                    deadline = now + (3 if settle is None else settle)
                # PERF logs are optional. Keep the original fallback for builds
                # without them, and never shorten the journal observation windows.
                if observed is not None and settle is None and "Home first frame:" in text:
                    break
                if now >= deadline:
                    break
                if process.poll() is not None:
                    if settle is not None:
                        raise AssertionError(f"simulator exited during observation: {text[-2000:]}")
                    break
                time.sleep(min(0.2, deadline - now))
        finally:
            process.terminate()
            try:
                process.wait(timeout=10)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
    text = log_path.read_text(errors="replace")
    assert until in text, f"no {until!r} in the boot log:\n" + text[-4000:]
    lines = [line for line in text.splitlines() if "[MIGR]" in line or "SMOKE" in line]
    assert lines, "no migration line in the boot log:\n" + text[-4000:]
    return lines


def journal(fs):
    record = (fs / DATA / "migration.txt").read_bytes()
    assert len(record) == 256, len(record)
    return record.decode()


def crossink_card(fs, journal_on=False):
    """The card an older CrossInk firmware leaves: its data folder, its extra folder and the
    statistics backups beside them."""
    (fs / OLD / "epub_1").mkdir(parents=True)
    (fs / OLD / "epub_1" / "book.bin").write_bytes(b"cache")
    settings = {"clockUtcOffsetQ": 52, **({"diagLogEnabled": 1} if journal_on else {})}
    (fs / OLD / "crossink-settings.json").write_text(json.dumps(settings))
    (fs / OLD / "wifi.json").write_text(json.dumps({"credentials": [{"ssid": "home", "password": "secret"}]}))
    (fs / EXTRA / "hyphenation").mkdir(parents=True)
    (fs / EXTRA / "hyphenation" / "hyph-de.cphyph").write_bytes(b"pack")
    (fs / EXTRA / "sync.log").write_text("old sync line\n")
    (fs / EXTRA / "server.txt").write_text("server note\n")
    (fs / BACKUPS).mkdir()
    (fs / BACKUPS / "stats-1.bin").write_bytes(b"backup")


def check_crossink_items(root, extra, backups):
    """The CrossInk card's items, wherever the layout under test keeps them."""
    assert (root / "epub_1" / "book.bin").read_bytes() == b"cache"
    assert (extra / "hyphenation" / "hyph-de.cphyph").read_bytes() == b"pack"
    assert (extra / "sync.log").read_text().startswith("old sync line")
    assert (extra / "server.txt").read_text() == "server note\n"
    assert (backups / "stats-1.bin").read_bytes() == b"backup"
    assert json.loads((root / "wifi.json").read_text())["credentials"][0]["ssid"] == "home"


def check_crossink(program, card):
    fs = card / "fs_"
    crossink_card(fs)
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    for gone in (OLD, EXTRA, BACKUPS):
        assert not (fs / gone).exists(), f"/{gone} is still there"
    check_crossink_items(fs / DATA, fs / DATA, fs / DATA / "stats-backup")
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
    attempts = {"ORBITINK_SIM_BOOT_ATTEMPTS_FILE": str(card / "boot-attempts.bin")}
    for crash in (1, 2):
        lines = boot(program, card, dict(attempts, ORBITINK_SIM_MIGRATION_CRASH="1"))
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


def check_crosspoint(program, card):
    fs = card / "fs_"
    (fs / OLD).mkdir(parents=True)
    (fs / OLD / "crossink-settings.json").write_text(json.dumps({"clockUtcOffsetQ": 52}))
    (fs / OLD / "state.json").write_text("{}")
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    assert not (fs / OLD).exists()
    for never in (EXTRA, BACKUPS, DATA + "/stats-backup", DATA + "/legacy"):
        assert not (fs / never).exists(), f"/{never} was made up for a CrossPoint card"
    assert (fs / DATA / "state.json").exists()
    assert json.loads((fs / DATA / "crossink-settings.json").read_text()).get("clockTimeZone") == 3
    assert journal(fs).startswith("state=done\n"), journal(fs)


def check_readonly(program, card):
    fs = card / "fs_"
    (fs / OLD).mkdir(parents=True)
    (fs / OLD / "state.json").write_text("{}")
    if os.geteuid() == 0:
        # Root ignores the card's permission bits, so the case cannot run. A skip is
        # only accepted outside CI: on a runner it must fail rather than go green.
        if os.environ.get("CI"):
            raise AssertionError("readonly cannot run as root on CI: run the smoke as an unprivileged user")
        print("SKIP readonly: root ignores the card's permission bits (CI runs it as a user)", flush=True)
        return "skipped"
    before = sorted(str(p.relative_to(fs)) for p in fs.rglob("*"))
    for path in [fs, fs / OLD]:
        path.chmod(0o555)
    try:
        lines = boot(program, card)
    finally:
        for path in [fs, fs / OLD]:
            path.chmod(0o755)
    assert any("Data folder failed" in line for line in lines), lines
    assert sorted(str(p.relative_to(fs)) for p in fs.rglob("*")) == before, "a read-only card was changed"


def check_usb_flash(program, card):
    fs = card / "fs_"
    crossink_card(fs, journal_on=True)
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    smoke = {"ORBITINK_SIMULATOR_SMOKE_TEST": "1", "ORBITINK_SIMULATOR_SMOKE_DATA_LAYOUT": "usb-flash"}
    # The journal writes its buffer every 30 s: 35 s after the action, any write would show.
    lines = boot(program, card, smoke, settle=35, until="old layout ready for a USB flash")
    assert any("Old layout for a USB flash: old layout restored" in line for line in lines), lines
    assert not (fs / DATA).exists(), f"a data folder came back: {sorted(p.name for p in (fs / DATA).rglob('*'))}"
    assert not list(fs.glob(".orbitink*")), sorted(p.name for p in fs.iterdir())
    check_crossink_items(fs / OLD, fs / EXTRA, fs / BACKUPS)
    # The next boot of this firmware (no flash after all) moves everything again.
    lines = boot(program, card)
    assert any("Data folder: migrated" in line for line in lines), lines
    for gone in (OLD, EXTRA, BACKUPS):
        assert not (fs / gone).exists(), f"/{gone} is still there"
    check_crossink_items(fs / DATA, fs / DATA, fs / DATA / "stats-backup")
    assert journal(fs).startswith("state=done\n"), journal(fs)


def check_cancelled_install(program, card):
    fs = card / "fs_"
    crossink_card(fs)
    smoke = {"ORBITINK_SIMULATOR_SMOKE_TEST": "1", "ORBITINK_SIMULATOR_SMOKE_DATA_LAYOUT": "cancelled-install"}
    lines = boot(program, card, smoke, until="after a cancelled install")
    assert any("Old layout for an older image: old layout restored" in line for line in lines), lines
    assert any("Data folder after a cancelled install: migrated" in line for line in lines), lines
    for gone in (OLD, EXTRA, BACKUPS):
        assert not (fs / gone).exists(), f"/{gone} is still there"
    check_crossink_items(fs / DATA, fs / DATA, fs / DATA / "stats-backup")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--env", default="eego-a4-simulator")
    parser.add_argument("--only", help="run this case alone (for example readonly)")
    args = parser.parse_args()
    program = ROOT / ".pio/build" / args.env / "program"
    assert program.exists(), f"build the simulator first: pio run -e {args.env}"
    for name, check in (("crossink", check_crossink), ("resumed", check_resumed), ("conflict", check_conflict),
                        ("fresh", check_fresh), ("journal", check_journal), ("crashloop", check_crashloop),
                        ("crosspoint", check_crosspoint), ("readonly", check_readonly),
                        ("usb-flash", check_usb_flash), ("cancelled-install", check_cancelled_install)):
        if args.only and name != args.only:
            continue
        with tempfile.TemporaryDirectory(prefix=f"orbitink-migration-{name}-") as tmp:
            card = Path(tmp)
            (card / "fs_").mkdir()
            if check(program, card) != "skipped":
                print(f"PASS {args.env} {name}", flush=True)


if __name__ == "__main__":
    main()
