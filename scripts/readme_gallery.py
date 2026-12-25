#!/usr/bin/env python3
"""Capture the README's interface gallery from the simulators.

Every image is what the firmware itself drew: the eego-a4-simulator build (or
metalio-4plus-simulator, picked with ORBITINK_SIM_ENV) runs the real renderer,
theme and BookOrbit code against a throwaway BookOrbit server. Only the data
is invented (scripts/readme_gallery_data.py): the books, their covers, the text
on the reader page, the dictionary and the account's reading figures.

Steps:
  1. A private BookOrbit server (docker compose project "orbitink-gallery", on
     the integration suite's port) is seeded with the invented library.
  2. A reference SD card syncs the BookOrbit Home from it, then the snapshot's
     reading figures (streak, goal, badge, highlight, year) are filled in,
     because a fresh server has no reading history.
  3. Each shot copies that card, plays an input script, and saves the panel.
  4. The web portal is captured from the simulator's own HTTP server with a
     headless browser (Node Playwright).

The Metalio E-Ink 4 Plus images take the reference card the A4 run left, and
their names start with "metalio_".

Usage:
  python3 scripts/readme_gallery.py                 # the images README.md shows, into docs/images/screenshots
  python3 scripts/readme_gallery.py --reuse-card --only reader   # one shot from the last reference card
  ORBITINK_SIM_ENV=metalio-4plus-simulator python3 scripts/readme_gallery.py --reuse-card   # the 4 Plus images
  python3 scripts/readme_gallery.py --only settings --language FR --out /tmp/shots   # work captures, elsewhere
  python3 scripts/readme_gallery.py --check         # READMEs, shots and folder agree (no simulator, used by CI)
  python3 scripts/readme_gallery.py --down          # stop and delete the gallery server

Needs: docker, xvfb-run, Pillow, Node with Playwright, and
`pio run -e eego-a4-simulator` or `-e metalio-4plus-simulator` (after test/integration/ci/patch_simulator_package.py).
"""

from __future__ import annotations

import argparse
import ctypes
import datetime as dt
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INTEGRATION = ROOT / "test" / "integration"
sys.path[:0] = [str(INTEGRATION / "harness"), str(INTEGRATION / "seed"), str(ROOT / "scripts")]
os.environ.setdefault("ORBITINK_SIM_ENV", "eego-a4-simulator")

import readme_gallery_data as data  # noqa: E402
from kosync import BASE_URL, ENV, AdminClient, KosyncDevice, partial_md5  # noqa: E402
from formats import write_progress_bin  # noqa: E402
from sim import (HOME_TILE_SYNC, PANEL, PROGRAM, SIM_ENV, SimFs, file_transfer_portal,  # noqa: E402
                 run_simulator)

WORK = ROOT / ".pio" / "readme-gallery"
OUT = ROOT / "docs" / "images" / "screenshots"
COMPOSE_FILE = INTEGRATION / "docker-compose.yml"
PROJECT = "orbitink-gallery"
READMES = ("README.md", "README.fr.md")

USER = {"username": "camille", "name": "Camille", "email": "camille@example.test", "password": "Gallery-Only-1"}
KOSYNC = {"username": "camille-sync", "password": "GallerySync1"}
OTHER_DEVICE = "orbitink-gallery-boox"

OPEN_BOOK = data.BOOKS[0]
ON_CARD = data.BOOKS[:12]  # the books already on the SD card, for the Library and the reader
READING = {0: 0.34, 1: 0.62, 2: 0.18, 5: 0.81}  # server progress, by index in data.BOOKS
FINISHED = [3, 4, 6, 9, 13]
COLLECTIONS = {"By the Sea": [0, 1, 6, 8, 11, 16], "Winter Evenings": [2, 5, 9, 12, 19, 21]}
DICTIONARY_DIR = "/dictionaries/Pocket English"


# --- the gallery server ------------------------------------------------------------


def compose(*args: str, check: bool = True) -> subprocess.CompletedProcess:
    server_dir = WORK / "server"
    server_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(INTEGRATION / ".env", server_dir / ".env")
    (server_dir / "library-dock").mkdir(exist_ok=True)
    return subprocess.run(["docker", "compose", "-f", str(COMPOSE_FILE), "--project-directory", str(server_dir),
                           "-p", PROJECT, *args], check=check)


def library_files() -> list[Path]:
    folder = WORK / "library"
    folder.mkdir(parents=True, exist_ok=True)
    files = []
    for index, book in enumerate(data.BOOKS):
        path = folder / f"{book.title} - {book.author}.epub"
        if not path.exists():
            data.write_epub(book, index, path)
        files.append(path)
    return files


def seed_server(files: list[Path]) -> None:
    admin = AdminClient(BASE_URL)
    admin.wait_healthy(timeout_s=240)
    if not admin.try_login(USER["username"], USER["password"]):
        admin.setup(ENV["SETUP_BOOTSTRAP_TOKEN"], **USER)
        admin.login(USER["username"], USER["password"])
    admin.ensure_koreader_credentials(**KOSYNC)
    library_id, _ = admin.ensure_library("Library", "/data/library")
    if admin.book_count() < len(files):
        for path in files:
            admin.upload_book(library_id, path)
    deadline = time.monotonic() + 300
    while True:
        ids = admin.find_book_ids([book.title for book in data.BOOKS])
        if len(ids) == len(data.BOOKS):
            break
        if time.monotonic() > deadline:
            raise RuntimeError(f"only {len(ids)}/{len(data.BOOKS)} books indexed by the server")
        time.sleep(3)
    book_id = [ids[book.title] for book in data.BOOKS]
    for name, members in COLLECTIONS.items():
        admin.ensure_collection(name, "book", [book_id[i] for i in members])

    peer = KosyncDevice(BASE_URL, KOSYNC["username"], KOSYNC["password"], OTHER_DEVICE)
    peer.auth()
    now = int(time.time())
    for n, (index, share) in enumerate(READING.items()):
        peer.put_progress(partial_md5(files[index]), "/body/DocFragment[3]/body/p[2]/text().0", share,
                          timestamp=now - 3600 * (n + 1))
        peer.set_read_status(book_id[index], "reading")
    for index in FINISHED:
        peer.set_read_status(book_id[index], "read")
    print(f"Server seeded: {len(files)} books, {len(COLLECTIONS)} collections")


# --- the reference card ------------------------------------------------------------


class HomeHead(ctypes.LittleEndianStructure):
    """The head of BookOrbitHomeSnapshot (src/BookOrbitHomeStore.h), up to the books."""

    _fields_ = [("generatedAt", ctypes.c_uint32), ("fetchDay", ctypes.c_uint32),
                ("localFinishedAtFetch", ctypes.c_uint32), ("totalBooks", ctypes.c_int32),
                ("authors", ctypes.c_int32), ("series", ctypes.c_int32), ("collections", ctypes.c_int32),
                ("continueTotal", ctypes.c_int32), ("goalBooks", ctypes.c_int16),
                ("goalCompleted", ctypes.c_int16), ("goalYear", ctypes.c_int16),
                ("currentStreak", ctypes.c_int16), ("longestStreak", ctypes.c_int16),
                ("badgeProgress", ctypes.c_uint16), ("badgeThreshold", ctypes.c_uint16),
                ("yearFirstDay", ctypes.c_uint32), ("yearDayCount", ctypes.c_uint16),
                ("lastSevenDays", ctypes.c_uint8), ("continueCount", ctypes.c_uint8),
                ("shelfCount", ctypes.c_uint8), ("displayName", ctypes.c_char * 24),
                ("badgeName", ctypes.c_char * 32), ("highlightText", ctypes.c_char * 180),
                ("highlightBook", ctypes.c_char * 46)]


LOCAL_FINISHED = 19  # completedBooks in this device's own stats
HOME_MAGIC = 0x484F4242
DAY_ZERO = dt.date(2000, 1, 1)  # readingStatsDayIndex() counts days from here
HOME_VERSION = 5
HIGHLIGHT = ("Every lighthouse is a promise kept to strangers: someone is watching, "
             "someone will keep watch tomorrow.")


def year_minutes(first_day: dt.date, today: dt.date) -> list[int]:
    """An invented but plausible reading year: most evenings, longer at weekends, a gap
    in early spring, and an unbroken run over the last two weeks."""
    minutes = []
    day = first_day
    n = 0
    while day <= today:
        seed = (n * 37 + 11) % 23
        recent = (today - day).days < 14
        if not recent and (seed in (0, 5, 9) or 60 <= n <= 66):
            value = 0
        else:
            value = 15 + seed * 2 + (25 if day.weekday() >= 5 else 0)
        minutes.append(value)
        day += dt.timedelta(days=1)
        n += 1
    return minutes


def fill_reading_figures(card: SimFs) -> None:
    path = card.orbitink / "bookorbit_home.bin"
    raw = bytearray(path.read_bytes())
    magic, version, size = struct.unpack_from("<IHH", raw)
    assert magic == HOME_MAGIC and version == HOME_VERSION, "unexpected Home snapshot format"
    head = HomeHead.from_buffer(raw, 8)
    today = dt.date.fromordinal(DAY_ZERO.toordinal() + head.fetchDay)
    first = dt.date(today.year, 1, 1)
    minutes = year_minutes(first, today)
    # The goal adds the books this device finished since the fetch to the server's count.
    head.goalBooks, head.goalCompleted, head.goalYear = 24, 19, today.year
    head.localFinishedAtFetch = LOCAL_FINISHED
    head.currentStreak, head.longestStreak = 14, 31
    head.badgeProgress, head.badgeThreshold = 46, 50
    head.badgeName = b"Night Owl"
    head.highlightText = HIGHLIGHT.encode()
    head.highlightBook = OPEN_BOOK.title.encode()
    head.lastSevenDays = 0x7F
    head.yearFirstDay = head.fetchDay - (today - first).days
    head.yearDayCount = len(minutes)
    head.displayName = USER["name"].encode()
    body = bytes(raw[: 8 + size]) + struct.pack(f"<{len(minutes)}H", *minutes)
    path.write_bytes(body)


def set_progress(card: SimFs, book: str, page: int) -> None:
    """Puts the book back on a page of its first chapter. The reader's newer position
    records would win over progress.bin, so they go."""
    progress = card.progress_file(book)
    for name in ("progress.bin.bak", "progress-path.bin", "progress_percent.bin"):
        (progress.parent / name).unlink(missing_ok=True)
    (card.book_state_dir(card.path(book)) / "progress.bin").unlink(missing_ok=True)
    write_progress_bin(progress, 0, page, 4)


def open_book_path(card: SimFs) -> str:
    matches = sorted(card.fs.rglob(f"{OPEN_BOOK.title}.epub"))
    assert matches, "the open book is not on the card"
    return "/" + str(matches[0].relative_to(card.fs))


def write_local_stats(card: SimFs, today_index: int) -> None:
    """This device's own reading totals, in the v3 global stats layout the firmware still
    reads and migrates (GlobalReadingStats.cpp): what the Statistics page's local tiles show."""
    hour = 3600
    time_of_day = [9 * hour, 21 * hour, 88 * hour, 46 * hour]  # morning, afternoon, evening, night
    day_of_week = [18 * hour, 16 * hour, 17 * hour, 15 * hour, 19 * hour, 41 * hour, 38 * hour]  # Monday first
    raw = struct.pack("<BIIII4I7II92sH", 3, 412, sum(time_of_day), 9184, LOCAL_FINISHED, *time_of_day, *day_of_week,
                      today_index, bytes(92), 31)
    assert len(raw) == 159
    (card.orbitink / "global_stats.bin").write_bytes(raw)


def build_card(files: list[Path], card_root: Path) -> SimFs:
    if card_root.exists():
        shutil.rmtree(card_root)
    card_root.mkdir(parents=True)
    card = SimFs(card_root, KOSYNC)
    card.write_settings()
    for path in files[: len(ON_CARD)]:
        card.place(path, f"/books/{path.name}")
    data.write_dictionary(card.path(DICTIONARY_DIR))
    # The dictionary chosen in Settings: its files' common path, without extension.
    (card.orbitink / "dictionary.bin").write_text(f"{DICTIONARY_DIR}/gallery")
    run_simulator(card, input_script=HOME_TILE_SYNC, choice="none", timeout_s=25)
    assert (card.orbitink / "bookorbit_home.bin").exists(), "the BookOrbit Home never synced"
    fill_reading_figures(card)
    fetch_day = HomeHead.from_buffer_copy((card.orbitink / "bookorbit_home.bin").read_bytes(), 8).fetchDay
    write_local_stats(card, fetch_day)
    # The sync filed the books by the account's naming template. Read the Almanac there for
    # a little over two minutes, the least a Finish by forecast takes: taps on the right turn
    # the page, and Back leaves the reader, which saves its stats and cover thumbnails.
    book = open_book_path(card)
    card.set_asleep_in_book(book)
    set_progress(card, book, 0)
    turns = ";".join(f"{45000 * (n + 1)}:TAP:500,400" for n in range(2))
    run_simulator_wrapped(card, f"{turns};135000:BACK;141000:QUIT", {"SDL_VIDEODRIVER": "dummy"}, 170, [],
                          wake=True)
    set_progress(card, book, 1)
    card.set_open_book(book)
    (card_root / "simulator.log").unlink(missing_ok=True)
    return card


# --- shots -------------------------------------------------------------------------


@dataclass
class Shot:
    name: str
    script: list[str]  # input steps, "ms:KEY[:hold]" or "ms:TAP:x,y[,hold]"
    at_ms: int
    reading: bool = False  # wake straight into the open book
    settings: dict | None = None


READING_TYPE = {"fontSize": 11}  # points: a page closer to a printed book than the 14-point default

# The navigation bar at the foot of every main screen: Home, Books, BookOrbit, Settings.
METALIO = SIM_ENV == "metalio-4plus-simulator"
METALIO_PREFIX = "metalio_"
NAV_Y = 1166 if METALIO else 728
BOOKS, BOOKORBIT, SETTINGS = (f"3000:TAP:{x},{NAV_Y}" for x in ((264, 420, 576) if METALIO else (213, 339, 465)))


def shots() -> list[Shot]:
    """The current reader's shots: the tap positions are its own, in portrait pixels."""
    a4 = not METALIO
    cover = "492,335" if a4 else "540,360"  # the A4's info button, the 4 Plus's cover
    details = "470,570" if a4 else "570,907"
    menu = "SWIPE:276,600,276,200,200" if a4 else "SWIPE:342,1000,342,400,200"
    text = "420,480" if a4 else "470,770"
    drawer = "SWIPE:276,3,276,400,200" if a4 else "SWIPE:342,3,342,600,200"
    next_page, previous_page = ("500,400", "40,400") if a4 else ("640,600", "40,600")
    turns = [f"9000:TAP:{next_page}", f"11000:TAP:{previous_page}"]
    return [
        Shot("home", [], 6000),
        Shot("stats", [f"3000:TAP:{details}"], 7000),  # My reading, opened by Details on Home
        Shot("book", [f"3000:TAP:{cover}"], 7000),
        Shot("library", [BOOKS], 8000),
        Shot("catalog", [BOOKORBIT], 12000),
        Shot("settings", [SETTINGS], 7000),
        Shot("quick", [f"3000:{drawer}"], 7000),
        Shot("reader", turns, 14000, reading=True, settings=READING_TYPE),
        Shot("reader_menu", [f"9000:{menu}"], 12000, reading=True, settings=READING_TYPE),
        Shot("text", [f"8000:{menu}", f"10000:TAP:{text}"], 13500, reading=True, settings=READING_TYPE),
        Shot("dictionary", ["9000:TAP:352,226,1500"], 13000, reading=True, settings=READING_TYPE),
    ]


def shot_names() -> set[str]:
    return {shot.name for shot in shots()} | (set() if METALIO else {"portal"})


def image_name(shot: str) -> str:
    """A shot's file name, without extension: the 4 Plus images carry a prefix."""
    return f"{METALIO_PREFIX}{shot}" if METALIO else shot


def readme_images(readme: str) -> set[str]:
    """The gallery images a README shows, by file name."""
    text = (ROOT / readme).read_text(encoding="utf-8")
    return set(re.findall(r"docs/images/screenshots/([\w.-]+)", text))


def check_images() -> list[str]:
    """What disagrees between the READMEs, the shots and docs/images/screenshots."""
    english, french = (readme_images(name) for name in READMES)
    names = {shot.name for shot in shots()}
    available = {f"{name}.png" for name in names | {"portal"} | {METALIO_PREFIX + name for name in names}}
    stored = {path.name for path in OUT.iterdir()}
    problems = []
    if not english:
        problems.append(f"{READMES[0]} shows no gallery image")
    if english != french:
        problems.append(f"only one README shows: {', '.join(sorted(english ^ french))}")
    shown = english | french
    for text, names in (("no shot produces", shown - available),
                        ("missing from docs/images/screenshots", shown - stored),
                        ("stored but shown by no README", stored - shown)):
        if names:
            problems.append(f"{text}: {', '.join(sorted(names))}")
    return problems


def select_shots(only: list[str], language: str, out: Path) -> set[str]:
    """The shots to take. docs/images/screenshots only receives the English images the
    README shows; any other capture needs --out."""
    unknown = set(only) - shot_names()
    if unknown:
        raise ValueError(f"unknown shot: {', '.join(sorted(unknown))}")
    readme = {Path(name).stem for name in readme_images(READMES[0])}
    shown = {name for name in shot_names() if image_name(name) in readme}
    if out.resolve() == OUT.resolve():
        extra = set(only) - shown
        if extra:
            raise ValueError(f"not shown by the README, use --out: {', '.join(sorted(extra))}")
        if language:
            raise ValueError("--language is for work captures, use --out")
    return set(only) or shown


# A web page never shows a capture at its own size, and a browser blurs the A4's black and
# white pixels when it rescales them. Drawn as 2 x 2 blocks, they stay sharp at 276 px wide on
# ordinary, 2x and 3x screens. The 4 Plus's grays gain nothing from it.
PIXEL_SCALE = 1 if METALIO else 2


def to_png(bmp: Path, png: Path) -> None:
    from PIL import Image

    image = Image.open(bmp).convert("L")
    assert image.width < image.height, f"{bmp.name} is not a portrait capture: {image.size}"
    low, high = image.getextrema()
    assert low != high, f"{bmp.name} is one flat shade ({low}): the window was not read back"
    if PIXEL_SCALE > 1:
        image = image.resize((image.width * PIXEL_SCALE, image.height * PIXEL_SCALE), Image.Resampling.NEAREST)
    image.save(png, optimize=True)


def card_at(root: Path) -> SimFs:
    """A copied reference card, without SimFs's fresh-card setup."""
    card = SimFs.__new__(SimFs)
    card.root, card.fs, card.orbitink = root, root / "fs_", root / "fs_" / ".orbitink"
    return card


def run_shot(reference: Path, shot: Shot, out: Path, language: str = "") -> None:
    with tempfile.TemporaryDirectory(prefix="orbitink-shot-") as tmp:
        root = Path(tmp) / "card"
        shutil.copytree(reference, root)
        card = card_at(root)
        if shot.settings:
            card.update_settings(**shot.settings)
        if language:
            card.update_settings(language=language)
        if shot.reading:
            book = open_book_path(card)
            card.set_asleep_in_book(book)
            set_progress(card, book, 0)
        bmp = Path(tmp) / f"{shot.name}.bmp"
        quit_ms = shot.at_ms + 1500
        script = ";".join([*shot.script, f"{quit_ms}:QUIT"])
        env = {"SDL_VIDEODRIVER": "x11", "CROSSPOINT_SIM_SCREENSHOTS": f"{shot.at_ms}:{bmp}"}
        xvfb = ["xvfb-run", "-a", "-s", "-screen 0 1280x1024x24"]
        run_simulator_wrapped(card, script, env, timeout_s=quit_ms // 1000 + 20, xvfb=xvfb,
                              wake=shot.reading)
        assert bmp.exists(), f"{shot.name}: no screenshot (see {root / 'simulator.log'})"
        to_png(bmp, out / f"{image_name(shot.name)}.png")


def run_simulator_wrapped(card: SimFs, script: str, extra_env: dict[str, str], timeout_s: int,
                          xvfb: list[str], wake: bool) -> None:
    env = os.environ.copy()
    env.update(extra_env)
    env["CROSSPOINT_SIM_INPUT_SCRIPT"] = script
    if wake:
        env["CROSSPOINT_SIM_WAKE_REASON"] = "power"
    for name in ("ORBITINK_SIM_BOOKORBIT_CHOICE", "ORBITINK_SIM_BOOKORBIT_QUIT_AFTER_SYNC"):
        env.pop(name, None)
    with (card.root / "simulator.log").open("w") as log:
        subprocess.run([*xvfb, str(PROGRAM)], cwd=card.root, env=env, stdout=log, stderr=subprocess.STDOUT,
                       timeout=timeout_s, check=False)


def portal_shot(reference: Path, out: Path) -> None:
    with tempfile.TemporaryDirectory(prefix="orbitink-portal-") as tmp:
        root = Path(tmp) / "card"
        shutil.copytree(reference, root)
        card = card_at(root)
        with file_transfer_portal(card) as url:
            env = {**os.environ}
            npm_root = subprocess.run(["npm", "root", "-g"], capture_output=True, text=True).stdout.strip()
            if npm_root:  # a globally installed Playwright
                env["NODE_PATH"] = os.pathsep.join(filter(None, [env.get("NODE_PATH"), npm_root]))
            subprocess.run(["node", str(ROOT / "scripts" / "readme_gallery_portal.cjs"), url,
                            str(out / "portal.png")], check=True, cwd=tmp, env=env)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--only", action="append", default=[])
    parser.add_argument("--reuse-card", action="store_true", help="keep the last reference card")
    parser.add_argument("--down", action="store_true", help="stop and delete the gallery server")
    parser.add_argument("--language", default="", help="interface language of the shots, such as FR (design reviews)")
    parser.add_argument("--check", action="store_true", help="compare the READMEs, the shots and the stored images")
    args = parser.parse_args()

    if args.check:
        problems = check_images()
        for problem in problems:
            print(f"README gallery: {problem}", file=sys.stderr)
        return 1 if problems else 0
    if args.down:
        compose("down", "-v", check=False)
        return 0
    try:
        wanted = select_shots(args.only, args.language, args.out)
    except ValueError as error:
        parser.error(str(error))
    if not PROGRAM.is_file():
        sys.exit(f"{PROGRAM} missing: build {SIM_ENV} first")
    args.out.mkdir(parents=True, exist_ok=True)
    files = library_files()
    reference = WORK / "card"
    if METALIO and not (args.reuse_card and reference.exists()):
        parser.error("the 4 Plus takes the card of an EEGO A4 run: run that first, then add --reuse-card")
    if not (args.reuse_card and reference.exists()):
        compose("up", "-d", "--wait")
        seed_server(files)
        build_card(files, reference)
    for shot in shots():
        if shot.name in wanted:
            run_shot(reference, shot, args.out, args.language)
            print(f"ok {shot.name}")
    if "portal" in wanted:
        portal_shot(reference, args.out)
        print("ok portal")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
