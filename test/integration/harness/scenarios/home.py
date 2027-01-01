"""The BookOrbit Home theme: the tile's sync and the snapshot the page draws from, and the
sleep sync's refresh of the snapshot."""

from __future__ import annotations

import json
import struct

from server import load_seed, server_with_failing_progress, sim_device
from sim import BOOKORBIT_SYNC_FAILED, HOME_TILE_SYNC, SimFs, in_place_env, presses, run_simulator, sd_card, sleep_sync

# /.orbitink/bookorbit_home.bin, BookOrbitHomeSnapshot.
# BookOrbitHomeBook: int32 id, uint32 coverVersion, uint8 progress, bool hasCover, char[46]
# title, char[32] author.
HOME_BOOK = struct.Struct("<iIBB46s32s")
# BookOrbitHomeShelf: its BookOrbitHomeShelfSource (kind, char id[20], char name[46]), the
# book count, then its four books.
HOME_SHELF_HEAD = struct.Struct("<B20s46sB")
HOME_SHELF_SIZE = HOME_SHELF_HEAD.size + 4 * HOME_BOOK.size
HOME_SHELF_KIND = {"discover": 0, "recently_added": 1, "want_to_read": 2, "collection": 3, "smart_scope": 4,
                   "up_next_in_series": 5}


def home_snapshot_header(fs: SimFs) -> tuple[int, int] | None:
    """The Home snapshot's (version, stored struct size), or None without a snapshot."""
    path = fs.orbitink / "bookorbit_home.bin"
    if not path.exists():
        return None
    magic, version, size = struct.unpack_from("<IHH", path.read_bytes())
    assert magic == 0x484F4242, f"unexpected Home snapshot magic {magic:#x}"
    return version, size


def home_snapshot_continue_total(fs: SimFs) -> int:
    """The snapshot's continueTotal: the eighth 4-byte field of BookOrbitHomeSnapshot."""
    return struct.unpack_from("<i", (fs.orbitink / "bookorbit_home.bin").read_bytes(), 8 + 7 * 4)[0]


# BookOrbitHomeSnapshot's shelfCount, after its counts, dates and lastSevenDays.
HOME_SNAPSHOT_SHELF_COUNT_OFFSET = 56
HOME_SNAPSHOT_SHELVES = 6


def home_snapshot_shelves(fs: SimFs) -> list[dict]:
    """The shelves the snapshot lists, in use from the first: the last fields of
    BookOrbitHomeSnapshot."""
    raw = (fs.orbitink / "bookorbit_home.bin").read_bytes()
    _, version, size = struct.unpack_from("<IHH", raw)
    assert version == 5, f"unexpected Home snapshot version {version}"
    count = raw[8 + HOME_SNAPSHOT_SHELF_COUNT_OFFSET]
    assert count <= HOME_SNAPSHOT_SHELVES, f"the snapshot claims {count} shelves"
    shelves = []
    for index in range(count):
        base = 8 + size - (HOME_SNAPSHOT_SHELVES - index) * HOME_SHELF_SIZE
        kind, source_id, name, count = HOME_SHELF_HEAD.unpack_from(raw, base)
        books = [HOME_BOOK.unpack_from(raw, base + HOME_SHELF_HEAD.size + i * HOME_BOOK.size)
                 for i in range(count)]
        shelves.append({"kind": kind, "sourceId": source_id.split(b"\0")[0].decode(),
                        "name": name.split(b"\0")[0].decode(), "ids": [book[0] for book in books],
                        "authors": {book[0]: book[5].split(b"\0")[0].decode() for book in books}})
    return shelves


def scenario_home_theme_refresh() -> None:
    """The BookOrbit Home's tile refreshes its snapshot, from a boot with no open book,
    and decodes every cover it fetched."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings()
        assert home_snapshot_header(fs) is None
        run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=14)
        assert home_snapshot_header(fs) is not None, "the tile wrote no Home snapshot"
        covers = fs.orbitink / "bookorbit_home"
        decoded = {path.name for path in covers.glob("*.bmp")}
        assert decoded, "the refresh decoded no cover"
        kept = [path.stem for path in covers.glob("*.jpg")]
        assert kept, "the refresh kept no fetched cover"
        undecoded = [stem for stem in kept if not any(name.startswith(stem + "_") for name in decoded)]
        assert not undecoded, f"covers stayed undecoded with Wi-Fi off: {undecoded}"



def scenario_home_refresh_in_place() -> None:
    """EEGO A4 with enough memory: the same refresh runs and comes back to Home with no
    restart; short of memory for the exchange, it starts again from its network boot."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.write_settings()
        output = run_simulator(fs, f"{HOME_TILE_SYNC};20000:QUIT", choice="none", timeout_s=40,
                               extra_env=in_place_env())
        assert "Silent restart" not in output, f"the refresh restarted:\n{output[-3000:]}"
        assert home_snapshot_header(fs) is not None, "the tile wrote no Home snapshot"
        assert list((fs.orbitink / "bookorbit_home").glob("*.bmp")), "the refresh decoded no cover"
        after = output.split("Network screen closes in place", 1)[1]
        assert "Entering activity: Home" in after, f"Home did not come back:\n{after[-2000:]}"

    with sd_card(manifest) as fs:
        fs.write_settings()
        output = run_simulator(fs, HOME_TILE_SYNC, choice="none", timeout_s=14, after_reboot_script="9000:QUIT",
                               extra_env=in_place_env(free=104_000, wifi=65_000))
        assert "Not enough memory to refresh in place: restarting" in output, output[-3000:]
        assert output.count("Silent restart to RestartHomeRefresh") == 1, output[-3000:]


def scenario_home_also_reading_link() -> None:
    """The sync counts the books in progress for the Home's "Also reading" (the Metalio's R3
    Home lists two of them; the A4's has no room, as in the design). On the A4 the books in
    progress stay two taps away through the navigation bar's BookOrbit destination and its
    Catalog row, which opens the catalog root."""
    manifest, _ = load_seed()
    reading_total = sim_device(manifest).catalog_page(size=1, format="epub", readStatus="reading")["total"]
    with sd_card(manifest) as fs:
        fs.write_settings()
        run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=14)
        assert home_snapshot_header(fs) is not None, "the tile wrote no Home snapshot"
        assert home_snapshot_continue_total(fs) == reading_total, \
            f"snapshot counts {home_snapshot_continue_total(fs)} books in progress, the server {reading_total}"

        # The navigation bar's third cell (R3: 276-402 x 688-768 on the A4), then the
        # BookOrbit page's Catalog button, just above the navigation bar (608-680).
        script = ";".join(["3000:TAP:339,728", "3800:TAP:150,645", "14000:QUIT"])
        run_simulator(fs, input_script=script, choice="none", timeout_s=40)

        caches = fs.list_caches()
        assert any("sections" in c for c in caches), "the BookOrbit destination did not open the catalog root"


def scenario_removed_theme_boots_orbitink() -> None:
    """A reader left on Classic (0), Lyra (1), Minimal (5), a theme removed earlier (Lyra
    Carousel, 4) or an out-of-range value (9, 255) starts on the OrbitInk Home: the theme
    is replaced at load, the settings file is saved again without it, and the other
    settings stay. The same holds for the legacy binary settings.bin, migrated to JSON."""
    manifest, _ = load_seed()
    for theme in (0, 1, 5, 4, 9, 255):
        with sd_card(manifest) as fs:
            fs.write_settings(uiTheme=theme, screenInverted=1)
            output = run_simulator(fs, input_script="6000:QUIT", choice="none", timeout_s=20)
            assert f"Theme {theme} replaced by the OrbitInk theme" in output, f"theme {theme} was not replaced"
            assert "Entering activity: Home" in output, f"theme {theme}: Home did not open"
            saved = json.loads((fs.orbitink / "crossink-settings.json").read_text())
            assert "uiTheme" not in saved, f"theme {theme} stayed in the settings file"
            assert saved.get("screenInverted") == 1, f"theme {theme}: the other settings were not kept"

    # settings.bin (CrossPointSettings::loadFromBinaryFile): version 2, then the count of
    # stored fields; uiTheme is the 21st. Refresh frequency (the 13th) checks the rest.
    refresh_frequency = 4
    for theme in (1, 5, 255):
        with sd_card(manifest) as fs:
            fields = bytearray(21)
            fields[12] = refresh_frequency
            fields[20] = theme
            (fs.orbitink / "crossink-settings.json").unlink()  # the card predates JSON settings
            (fs.orbitink / "settings.bin").write_bytes(bytes([2, len(fields)]) + bytes(fields))
            output = run_simulator(fs, input_script="6000:QUIT", choice="none", timeout_s=20)
            assert f"Theme {theme} replaced by the OrbitInk theme" in output, f"binary theme {theme} was not replaced"
            assert "Entering activity: Home" in output, f"binary theme {theme}: Home did not open"
            assert (fs.orbitink / "settings.bin.bak").exists(), f"binary theme {theme}: settings.bin not migrated"
            saved = json.loads((fs.orbitink / "crossink-settings.json").read_text())
            assert "uiTheme" not in saved, f"binary theme {theme} reached the settings file"
            assert saved.get("refreshFrequency") == refresh_frequency, \
                f"binary theme {theme}: the other settings were not kept ({saved.get('refreshFrequency')})"


def scenario_home_swap_library_files() -> None:
    """Swap Library/Files (Display): the navigation bar's second cell, Library by default,
    opens the file browser once the swap is on. The file browser is then a tab: its own
    navigation bar's Settings cell opens Settings, and the Library, reached from the Menu, is
    a nested screen whose back arrow returns Home."""
    manifest, _ = load_seed()
    # The navigation bar's second cell (R3: 150-276 x 688-768 on the A4).
    script = ";".join(["4000:TAP:213,728", "9000:QUIT"])
    for swapped, opened, other in ((False, "Library", "FileBrowser"), (True, "FileBrowser", "Library")):
        with sd_card(manifest) as fs:
            fs.write_settings(swapLibraryFiles=int(swapped))
            output = run_simulator(fs, input_script=script, choice="none", timeout_s=20)
            assert f"Entering activity: {opened}" in output, f"swap {swapped}: the Library tab did not open {opened}"
            assert f"Entering activity: {other}" not in output, f"swap {swapped}: the Library tab opened {other}"

    with sd_card(manifest) as fs:
        fs.write_settings(swapLibraryFiles=1)
        # Files tab; a tap where a back arrow would be does nothing on the tab's root (a main
        # destination), then its bar's Settings cell (465, 728) opens Settings.
        script = ";".join(["4000:TAP:213,728", "6500:TAP:60,85", "8500:TAP:465,728", "11500:QUIT"])
        output = run_simulator(fs, input_script=script, choice="none", timeout_s=20)
        tail = output[output.index("Entering activity: FileBrowser"):]
        assert "Entering activity: Home" not in tail.split("Entering activity: Settings")[0], \
            "the Files tab's root still has a back target"
        assert "Entering activity: Settings" in tail, "the Files tab's navigation bar did not open Settings"
    with sd_card(manifest) as fs:
        fs.write_settings(swapLibraryFiles=1)
        # Back opens the Menu on In progress; Library is its third row, after My reading; the back
        # arrow (24-100 x 48-124) returns Home.
        script = ";".join(["4000:BACK:120", *presses(5500, "DOWN", 2), "6500:CONFIRM:120", "10000:TAP:60,85",
                           "13000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="none", timeout_s=22)
        tail = output[output.index("Entering activity: Library"):]
        assert "Entering activity: Home" in tail, "the nested Library's back arrow did not return Home"


def scenario_sleep_sync_refreshes_home() -> None:
    """Sync on Sleep also refreshes the Home snapshot."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        fs.open_book(manifest["progress"][2], progress=(4, 0, 1))
        sleep_sync(fs)
        assert home_snapshot_header(fs) is not None, "the sleep sync wrote no Home snapshot"


def scenario_sleep_sync_failure_keeps_home() -> None:
    """A sleep sync that fails for the book leaves the Home snapshot alone: the tile dates
    the snapshot as the last sync, so refreshing it would report the failed sync as done.
    The server's progress endpoint fails while its dashboard still answers."""
    manifest, _ = load_seed()

    with sd_card(manifest) as fs, server_with_failing_progress() as url:
        fs.enable_sync_on_sleep()
        fs.update_bookorbit(serverUrl=url)
        fs.open_book(manifest["progress"][2], progress=(4, 0, 1))

        output = sleep_sync(fs)
        assert "Restarting into the BookOrbit sleep sync" in output, "sleep did not hand over to the sleep sync"
        assert "Sleep sync over (state=%d)" % BOOKORBIT_SYNC_FAILED in output, "the sleep sync did not fail"
        assert home_snapshot_header(fs) is None, "a failed sleep sync wrote a Home snapshot"
