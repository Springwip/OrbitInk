"""Summarise OrbitInk timing, memory, network and battery logs, keeping each capture separate.

Reads either a serial log of the debug build (page render and heap lines) or the file that
"Download all diagnostics" gives on the web portal, which any published build writes. The
second one is what compares two releases on a reader:

  1. install the version, then clear the diagnostics files, so the file holds one version;
  2. turn the journal and the detailed trace on, run the workload, download the file;
  3. python3 scripts/reader_metrics.py --table 1.1.0.txt 1.2.0-beta.1.txt

Times are read as the firmware wrote them:
  - "first frame" counts from the start of the application, not from the key press: the ROM
    and the bootloader run before it and are not in the logs;
  - "open" and "redraw" count from the end of the touch to the end of the render;
  - a TLS connection is "first" when it is the first one after a start, "next" otherwise.

Host names never reach the output: a server that is not a known public one is "server".
"""

import argparse
import csv
import math
import re
import statistics
import sys
from collections import defaultdict
from pathlib import Path

PAGE = re.compile(r"Page render ms: preview=(\d+) fonts=(\d+) draw=(\d+) display=(\d+) total=(\d+)\b")
HEAP = re.compile(
    r"reader (enter|exit after caches): internal free=(\d+) max=(\d+); psram free=(\d+) max=(\d+) total=(\d+)\b"
)

SECTION = re.compile(r"===== (\S+) =====$")
STAMP = re.compile(r"(?:[A-Z]{4} )?\[(\d+)\] (.*)$")
START = re.compile(r"\[DIAG\] Start (\S+) \(\w+(?:, [^)]*)?\) on \S+, reset=\w+, wake=(\w+)")
FRAME = re.compile(r"frame (\w+)(?: (\d+) ms after ([\w ]+))?: enter=\d+ draw=\d+ refresh=\d+ \| sd=(\d+) ")
READING = re.compile(r" \| book=(\d+) unzip=(\d+) layout=(\d+) font=(\d+)$")
OPENED = re.compile(r"screen open (\w+)$")
TLS = re.compile(r"New TLS connection to (\S+): first byte (\d+) ms, request (\d+) ms")
TLS_MEMORY = re.compile(r"TLS memory: internal (\d+)/(\d+) before, (\d+)/(\d+) after, low (\d+|unknown), "
                        r"psram (\d+)/(\d+), ([^,]+), (\S+)$")
RESTART_MEMORY = re.compile(r"Restart memory: internal (\d+)/(\d+), low (\d+), psram (\d+)/(\d+)$")
SESSION_MEMORY = re.compile(r"Network session memory: internal (\d+)/(\d+) before, (\d+)/(\d+) after, psram (\d+)/(\d+)$")
CARD_WRITES = re.compile(r"SD writes: (.+)$")
CARD_FAMILY = re.compile(r"(\w+)=(\d+)/(\d+)/(\d+)/(\d+)")
GUARD = re.compile(r"Memory guard ([\w-]+): refused, internal (\d+)/(\d+)$")
RECEIVED = re.compile(r"Received (\d+) bytes in (\d+) ms, of which (\d+) ms writing to the SD card")
WIFI_UP = re.compile(r"Connection poll: elapsed=(\d+)ms status=\d+/CONNECTED")
LIBRARY_SYNC = re.compile(r"Library sync: .*\((\d+) ms\)")
REPORT_FIELD = re.compile(r"(\w+)=(-?\d+)(?!\S)")

PUBLIC_HOSTS = ("github.com", "githubusercontent.com", "github.io")
# Report fields kept, by section of the report: (field, unit).
REPORT_FIELDS = {
    "[firmware]": (("image_bytes", "bytes"),),
    "[memory]": (("internal_free", "bytes"), ("internal_min", "bytes"), ("internal_largest", "bytes"),
                 ("psram_free", "bytes"), ("psram_largest", "bytes")),
    "[metrics]": (("alloc_failures", "count"), ("memory_fallbacks", "count"), ("files_opened", "count"),
                  ("files_open_peak", "count"), ("silent_restarts", "count")),
    "[battery]": (("awake_seconds", "s"), ("awake_tenths_per_hour", "0.1 %/h"), ("sleep_minutes", "min"),
                  ("sleep_tenths_per_day", "0.1 %/day")),
}
BENCH_FIELDS = (("sd_write_kbps", "KB/s"), ("sd_read_kbps", "KB/s"), ("cpu_fnv_4mb_ms", "ms"),
                ("psram_copy_mbps", "MB/s"), ("display_full_ms", "ms"), ("display_fast_ms", "ms"))
# A trace that starts this early was already on at boot: its first frame is the boot's.
BOOT_TRACE_MS = 2000


def samples(lines):
    """Page render and heap lines, the same in a serial log and in the journal."""
    groups = defaultdict(list)
    for line in lines:
        page = PAGE.search(line)
        if page:
            for name, value in zip(("preview", "fonts", "draw", "display", "total"), page.groups()):
                groups["page", name, "ms"].append(int(value))
            continue
        heap = HEAP.search(line)
        if heap:
            stage, free, largest, extra, block, total = heap.groups()
            groups[stage, "internal_free", "bytes"].append(int(free))
            groups[stage, "internal_largest", "bytes"].append(int(largest))
            if int(total):
                groups[stage, "psram_free", "bytes"].append(int(extra))
                groups[stage, "psram_largest", "bytes"].append(int(block))
    return groups


def sections(lines):
    """The files of a diagnostics bundle: {base name: lines}. Empty for a serial log."""
    out, current = {}, None
    for line in lines:
        line = line.rstrip("\r\n")
        header = SECTION.match(line)
        if header:
            current = out.setdefault(header.group(1).rsplit("/", 1)[-1], [])
        elif current is not None:
            current.append(line)
    return out


def host_kind(host):
    return next((known for known in PUBLIC_HOSTS if host == known or host.endswith("." + known)), "server")


def tls_memory_samples(fields, groups):
    """One new connection: what it had, its lowest point, and what it holds while open."""
    free, block, free_after, block_after = map(int, fields[:4])
    low, psram, psram_after, protocol = fields[4], int(fields[5]), int(fields[6]), fields[7]
    stage = f"tls memory {protocol}"  # TLS 1.2 and 1.3 do not cost the same: never averaged together
    for name, value in (("internal_free_before", free), ("internal_largest_before", block),
                        ("internal_largest_after", block_after), ("internal_held", free - free_after),
                        ("psram_held", psram - psram_after)):
        groups[stage, name, "bytes"].append(value)
    if low != "unknown":
        groups[stage, "internal_peak_use", "bytes"].append(free - int(low))


def memory_samples(text, groups):
    """The other lines about memory and the card. True when `text` was one of them."""
    restart = RESTART_MEMORY.search(text)
    if restart:
        for name, value in zip(("internal_free", "internal_largest", "internal_low", "psram_free", "psram_largest"),
                               restart.groups()):
            groups["before a restart", name, "bytes"].append(int(value))
        return True
    session = SESSION_MEMORY.search(text)
    if session:
        free, block, free_after, block_after, psram, psram_after = map(int, session.groups())
        for name, value in (("internal_lost", free - free_after), ("internal_largest_lost", block - block_after),
                            ("internal_largest_after", block_after), ("psram_lost", psram - psram_after)):
            groups["after wifi", name, "bytes"].append(value)
        return True
    writes = CARD_WRITES.search(text)
    if writes:  # one line per start of the firmware, so each sample is one period between two starts
        for family, *counts in CARD_FAMILY.findall(writes.group(1)):
            for name, unit, value in zip(("files", "bytes", "calls", "syncs"), ("count", "bytes", "count", "count"), counts):
                groups[f"sd writes {family}", name, unit].append(int(value))
        return True
    guard = GUARD.search(text)
    if guard:
        groups[f"memory guard {guard.group(1)}", "internal_free", "bytes"].append(int(guard.group(2)))
        groups[f"memory guard {guard.group(1)}", "internal_largest", "bytes"].append(int(guard.group(3)))
        return True
    return False


def journal_samples(lines, groups):
    started = {}
    connected = False
    for line in lines:
        stamp = STAMP.match(line)
        if not stamp:
            continue
        at, text = int(stamp.group(1)), stamp.group(2)
        if START.search(text):
            started, connected = {}, False
            continue
        tls = TLS.search(text)
        if tls:
            stage = f"tls {host_kind(tls.group(1))} {'next' if connected else 'first'}"
            connected = True
            groups[stage, "request", "ms"].append(int(tls.group(3)))
            if int(tls.group(2)):  # 0: not measured (a redirect)
                groups[stage, "first_byte", "ms"].append(int(tls.group(2)))
            continue
        memory = TLS_MEMORY.search(text)
        if memory:
            tls_memory_samples(memory.groups(), groups)
            continue
        if memory_samples(text, groups):
            continue
        received = RECEIVED.search(text)
        if received:
            size, total, card = map(int, received.groups())
            if size >= 262144 and total:  # smaller files measure the connection, not the rate
                groups["download", "rate", "KB/s"].append(round(size / 1.024 / total))
                groups["download", "card_share", "%"].append(round(100 * card / total))
            continue
        for pattern, key in ((WIFI_UP, ("wifi", "join", "ms")), (LIBRARY_SYNC, ("sync", "library", "ms"))):
            match = pattern.search(text)
            if match:
                groups[key].append(int(match.group(1)))
        for begin, end, key in (("Starting NTP sync", "NTP confirmed", ("wifi", "clock", "ms")),
                                ("Sleep sync starting", "Sleep sync over", ("sync", "at_sleep", "ms"))):
            if begin in text:
                started[key] = at
            elif end in text and key in started:
                groups[key].append(at - started.pop(key))


def trace_samples(lines, groups):
    opened, boot = set(), False
    for line in lines:
        stamp = STAMP.match(line)
        if not stamp:
            continue
        at, text = int(stamp.group(1)), stamp.group(2)
        if text.startswith("trace on"):
            opened, boot = set(), at < BOOT_TRACE_MS
            continue
        screen = OPENED.match(text)
        if screen:
            opened.add(screen.group(1))
            continue
        frame = FRAME.match(text)
        if not frame:
            continue
        name, after, _, card = frame.groups()
        if boot:
            groups[f"first frame {name}", "since_start", "ms"].append(at)
            boot = False
        elif after:
            stage = f"{'open' if name in opened else 'redraw'} {name}"
            groups[stage, "after_input", "ms"].append(int(after))
            groups[stage, "card", "ms"].append(int(card))
            reading = READING.search(text)
            for part, ms in zip(("book", "unzip", "layout", "font"), reading.groups() if reading else ()):
                groups[stage, part, "ms"].append(int(ms))
        opened.discard(name)


def report_samples(lines, groups):
    fields = ()
    for line in lines:
        if line.startswith("["):
            fields = REPORT_FIELDS.get(line.strip(), ())
        elif fields:
            values = dict(REPORT_FIELD.findall(line))
            for name, unit in fields:
                # -1: the firmware has not enough data to say.
                if name in values and int(values[name]) >= 0:
                    groups["report", name, unit].append(int(values[name]))


def bench_samples(lines, groups):
    for row in csv.DictReader(line for line in lines if "," in line):
        for name, unit in BENCH_FIELDS:
            if (row.get(name) or "").isdigit():
                groups["benchmark", name, unit].append(int(row[name]))


def versions(files):
    """Every firmware version that wrote in the journal, oldest first."""
    journal = files.get("system.2.log", []) + files.get("system.1.log", []) + files.get("system.log", [])
    return list(dict.fromkeys(m.group(1) for m in map(START.search, journal) if m))


def bundle_samples(files):
    journal = files.get("system.2.log", []) + files.get("system.1.log", []) + files.get("system.log", [])
    groups = samples(journal)
    journal_samples(journal, groups)
    trace_samples(files.get("trace.1.log", []) + files.get("trace.log", []), groups)
    report_samples(files.get("report.txt", []), groups)
    bench_samples(files.get("bench.csv", []), groups)
    return groups


def summary(values):
    ordered = sorted(values)
    n = len(ordered)
    return (n, ordered[0], statistics.median(ordered), ordered[math.ceil(0.95 * n) - 1],
            ordered[-1], values[0], values[-1])


def table(captures, out):
    """One row per measure, one column per capture: median, and how many samples made it."""
    out.write("| Stage | Metric | Unit |" + "".join(f" {name} |" for name, _ in captures) + "\n")
    out.write("|---|---|---|" + "---:|" * len(captures) + "\n")
    for key in sorted(set().union(*(groups for _, groups in captures))):
        cells = []
        for _, groups in captures:
            cells.append(f" {statistics.median(groups[key]):,.0f} (n={len(groups[key])}) |" if groups.get(key)
                         else " not measured |")
        out.write(f"| {key[0]} | {key[1]} | {key[2]} |" + "".join(cells) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("logs", nargs="+", type=Path, help="one log or diagnostics file per build and workload")
    parser.add_argument("--table", action="store_true", help="medians side by side, one column per file (Markdown)")
    args = parser.parse_args()
    captures = []
    for path in args.logs:
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        files = sections(lines)
        groups = bundle_samples(files) if files else samples(lines)
        if not groups:
            parser.error(f"{path}: no measurements found")
        found = versions(files)
        if len(found) > 1:
            print(f"warning: {path.name} mixes {len(found)} versions ({', '.join(found)}): "
                  "clear the diagnostics files after installing a version", file=sys.stderr)
        captures.append((path.name, groups))
    if args.table:
        table(captures, sys.stdout)
        return
    writer = csv.writer(sys.stdout)
    writer.writerow(("file", "stage", "metric", "unit", "count", "min", "median", "p95", "max", "first", "last"))
    for name, groups in captures:
        for key, values in sorted(groups.items()):
            writer.writerow((name, *key, *summary(values)))


if __name__ == "__main__":
    main()
