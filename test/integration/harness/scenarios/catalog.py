"""The BookOrbit catalog: browsing its sections and listings, which EPUBs it lists, sorts,
filters and list sections, long listings kept to a window of pages, and downloads with
the book actions around them.

Browsing never silent-reboots before exit, so input scripts drive it end to end and the
scenarios assert through the list cache the browser writes for each screen it loaded. The
EEGO A4 profile downloads in place, without a network boot of its own.
"""

from __future__ import annotations

import json
import re
import threading
from pathlib import Path

from formats import book_listings, listings_by_key, read_progress_bin, write_progress_bin
from kosync import BASE_URL, AdminClient, request_json
from server import (DROP, load_seed, mark_want_to_read, server_cutting_downloads, server_editing_covers,
                    server_listing_copies, sim_device, stall, unfinish_seeded_books, want_to_read_epubs)
from sim import (CATALOG_ROOT, SIM_DEVICE_ID, DOWNLOAD_STARTED, LIST_FILTER, LIST_SORT, TO_CATALOG,
                 SimFs, presses, run_simulator, sd_card)


# The catalog root's rows, from the top: Search, then Books (Continue reading, Recently
# added, All books, Want to Read, Up next in series), Browse (Authors, Series, Collections,
# SmartScopes, Libraries) and On this device (On device, In progress). The root opens on
# Continue reading, the row under Search.
# The root is opened with a finger, so it shows no focus: the first Down only shows it on
# Continue reading, each next one moves it.
TO_COLLECTIONS = TO_CATALOG + presses(11000, "DOWN", 8, step_ms=250) + ["12900:CONFIRM"]
TO_ALL_BOOKS = TO_CATALOG + presses(11000, "DOWN", 3) + ["13450:CONFIRM"]


def download_from_detail(at: int) -> list[str]:
    """Confirm on a book the reader does not have opens its details first (RFC-0001 book
    detail); "Download without opening" is the detail's second control: two Next presses
    select it, Confirm downloads, and the catalog stays open. A book already on the reader
    opens at the first Confirm instead, and the presses after it go to the reader."""
    return [f"{at}:CONFIRM", f"{at + 5000}:DOWN", f"{at + 5400}:DOWN", f"{at + 5800}:CONFIRM"]

def titles_match(listed, books: list[dict]) -> bool:
    """True when `listed` names each seeded book exactly once (INT-3). The server lists a
    book under its file name until its metadata scan ends, then under its OPF title: a
    scan can finish during a scenario, so either name is the book's. The reader only shows
    what the server sends."""
    remaining = list(listed)
    for book in books:
        names = (book["title"], Path(book["file"]).stem)
        hit = next((title for title in remaining if title in names), None)
        if hit is None:
            return False
        remaining.remove(hit)
    return not remaining


LISTING_PAGE_LOG = re.compile(r"Listing page (\d+) from (cache|server): (\d+) rows in memory from row (\d+)")


def scenario_catalog_collections_browse() -> None:
    """The catalog browser lists the server's Collections section and the books
    inside one. Browse-only: nothing mutates server-side, so this is repeatable as-is."""
    manifest, _ = load_seed()
    collection = manifest["collection"]

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([*TO_COLLECTIONS, "14500:CONFIRM", "17500:QUIT"])  # the seeded collection
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        roots = [c for c in caches if "sections" in c]
        assert roots and any(s["id"] == "collections" for s in roots[0]["sections"]), \
            f"Collections missing from the cached root: {roots}"
        facets = [c for c in caches if "hasNext" in c]
        assert any(i["title"] == collection["name"] for c in facets for i in c["items"]), \
            f"collection list never loaded: {facets}"
        books = book_listings(caches)
        assert books, "collection books were never listed"
        listed = [b["title"] for b in books[0]["items"]]
        expected = [(b["title"], Path(b["file"]).stem) for b in collection["books"]]
        assert titles_match(listed, collection["books"]), f"collection books mismatch: {listed} != {expected}"


def scenario_catalog_without_account_opens_setup() -> None:
    """Without a BookOrbit account the catalog says so and its button opens the BookOrbit
    settings, instead of an offline screen whose Retry could never succeed. Nothing is
    fetched: no Wi-Fi, no listing."""
    manifest, _ = load_seed()

    with sd_card(manifest) as fs:
        fs.update_bookorbit(username="", password_obf="", serverUrl="")
        # drawEmptyState()'s button on the A4's catalog root.
        script = ";".join([TO_CATALOG[0], "11000:TAP:275,297", "14000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        assert "No account: opening the BookOrbit settings" in output, \
            "the catalog's button did not open the BookOrbit settings"
        assert "Listing page" not in output and not fs.list_caches(), \
            "the catalog fetched without an account"


def scenario_catalog_account_set_up_returns_to_listing() -> None:
    """RV3-t (beta.3 n° 14): from the catalog without an account, the button opens the
    BookOrbit settings; typing the account there (scripted TEXT entries in the keyboard)
    and going back loads the catalog at once, whose Recently added row then lists books."""
    manifest, _ = load_seed()
    creds = manifest["kosync"]

    with sd_card(manifest) as fs:
        fs.update_bookorbit(username="", password_obf="")
        # A4 BookOrbit settings: Username row at y149, Password at y221, back arrow 55,84.
        script = ";".join([TO_CATALOG[0], "11000:TAP:275,297",
                           "13000:TAP:270,149", f"15000:TEXT:{creds['username']}",
                           "17000:TAP:270,221", f"19000:TEXT:{creds['password']}",
                           "21000:TAP:55,84",
                           "25000:TAP:500,82", "27000:TAP:147,221",  # "…", Recently added
                           "32000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90)

        assert "No account: opening the BookOrbit settings" in output, \
            "the catalog's button did not open the BookOrbit settings"
        assert output.count("Scripted text entry") == 2, "the account was not typed in"
        saved = json.loads(fs.path("/.orbitink/bookorbit.json").read_text())
        assert saved["username"] == creds["username"] and saved["password_obf"], saved.keys()
        assert "Account set up: loading the catalog" in output, \
            "going back with an account did not load the catalog"
        caches = fs.list_caches()
        assert any("totalBooks" in c for c in caches), "the catalog root was not loaded"
        recent = listings_by_key(caches, 2, 4).get(("recently_added", ""))
        assert "Listing page" in output and recent and recent["items"], "Recently added was never listed"


THUMBNAIL_GET = re.compile(r"GET: \S+/catalog/books/(\d+)/thumbnail")
DOWNLOAD_GET = re.compile(r"GET: \S+/catalog/files/(\d+)/download")
# The root list's Recently added row, then the grid's first cover and its download
# button (A4: three covers a line, the button in the cover's bottom right corner).
TO_RECENT_GRID = [*TO_CATALOG, "11000:TAP:147,221"]  # Recently added (72 px rows)
GRID_FIRST_COVER = (110, 230)
GRID_FIRST_BUTTON = (160, 330)


def scenario_catalog_grid_covers_and_download() -> None:
    """On the OrbitInk theme a server book listing is a grid of covers. The page's covers
    come from the server; touching a cover opens the book's details without downloading
    it, and the cover's button downloads it at once."""
    manifest, _ = load_seed()

    with sd_card(manifest) as fs:
        script = ";".join([
            *TO_RECENT_GRID,
            f"19000:TAP:{GRID_FIRST_COVER[0]},{GRID_FIRST_COVER[1]}",   # the details, no download
            "23000:BACK",
            f"25000:TAP:{GRID_FIRST_BUTTON[0]},{GRID_FIRST_BUTTON[1]}",  # downloads it
            "35000:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script="12000:QUIT")

        recent = listings_by_key(fs.list_caches(), 2, 4).get(("recently_added", ""))
        assert recent and recent["items"], "Recently added was never listed"
        page = [item["id"] for item in recent["items"][:6]]
        covers = {int(i) for i in THUMBNAIL_GET.findall(output)}
        assert len(covers) >= 3, f"the grid asked for {len(covers)} covers"
        assert covers <= {int(i) for i in page}, f"covers {covers} outside the first page {page}"

        menu = output.find("Entering activity: BookSheet")
        button = output.find("Grid button on book")
        assert menu >= 0, "touching a cover did not open the book's details"
        assert button > menu, "the cover's button was never reached"
        assert not DOWNLOAD_GET.search(output[:button]), "touching the cover downloaded the book"
        first = int(page[0])
        assert f"Grid button on book {first}" in output, f"the button was not the first book's ({first})"
        downloads = [int(i) for i in DOWNLOAD_GET.findall(output[button:])]
        assert downloads == [first], f"the button downloaded {downloads}, not book {first}"
        assert any(entry[0] == first for entry in fs.read_download_index()), \
            "the downloaded book is not in the download index"


def scenario_catalog_grid_cover_failure_ends_visit() -> None:
    """A cover transfer that fails ends the visit's covers: each try could hold the screen
    up to a connection timeout, so the next grid page asks for none either."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs, server_editing_covers(set(), drop_thumbnails=True) as (url, thumbnails):
        fs.update_bookorbit(serverUrl=url)
        script = ";".join([*TO_RECENT_GRID, "19000:SWIPE:276,600,276,200,300", "26000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
        assert "Listing page" in output, "Recently added was never listed"
        assert len(thumbnails) == 1, f"thumbnail requests after a failure: {thumbnails}"


def scenario_catalog_grid_cover_failure_after_cached_shelf() -> None:
    """The grid's own failure ends the visit's covers too, not only the shelf's: with the
    root shelf's covers already on the card, the shelf asks for none, so the one failed
    request is the grid's, and the next grid page asks for no more."""
    manifest, _ = load_seed()
    failing = threading.Event()
    with sd_card(manifest) as fs, server_editing_covers(set(), drop_thumbnails=failing) as (url, thumbnails):
        fs.update_bookorbit(serverUrl=url)
        run_simulator(fs, input_script=";".join([*TO_CATALOG, "16000:QUIT"]), choice="apply", timeout_s=60)
        assert thumbnails, "the root shelf fetched no cover to keep on the card"
        thumbnails.clear()
        failing.set()
        script = ";".join([*TO_RECENT_GRID, "19000:SWIPE:276,600,276,200,300", "26000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
        grid = output.find("Listing page")  # the root logs none: this is Recently added
        assert grid >= 0, f"Recently added was never listed: {output[-1500:]}"
        assert not THUMBNAIL_GET.search(output[:grid]), "the shelf asked again for covers already on the card"
        assert len(thumbnails) == 1, f"thumbnail requests after the grid's failure: {thumbnails}"


def scenario_catalog_local_lists_say_why_empty() -> None:
    """An empty On device or In progress list says what it lacks, not that the server has
    nothing: both are read from the card, and a new card has neither."""
    manifest, _ = load_seed()
    with sd_card(manifest) as fs:
        for downs, expected in ((11, "No BookOrbit book on this device yet."),
                                (12, "No book in progress on this device.")):
            script = ";".join([*TO_CATALOG, *presses(11000, "DOWN", downs, step_ms=250), "15000:CONFIRM",
                               "19000:QUIT"])
            output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
            shown = re.findall(r"Empty list: (.+)", output)
            assert shown and shown[-1].startswith(expected), f"the empty list said {shown}, not {expected!r}"


def scenario_catalog_filter_empties_list() -> None:
    """A filter that leaves no book says so and keeps the list's controls: the reader is
    told to change the filter, not that the server has nothing, and setting it back to
    All brings the books back from the same screen."""
    manifest, _ = load_seed()
    unfinish_seeded_books(manifest)
    server = sim_device(manifest)
    assert server.catalog_page(size=1, format="epub", readStatus="finished")["total"] == 0, \
        "the fixture has finished books: the Finished filter would not empty All books"
    with sd_card(manifest) as fs:
        script = ";".join([
            *TO_ALL_BOOKS,
            # A picker opened by touch: the first key press only shows where the focus is.
            f"16500:{LIST_FILTER}",                                  # filter picker, on All
            *presses(17000, "DOWN", 4), "18900:CONFIRM",             # -> Finished
            f"22500:{LIST_FILTER}",                                  # still on the list: picker again
            *presses(23000, "UP", 4), "24900:CONFIRM",               # -> All
            "29000:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
        shown = re.findall(r"Empty list: (.+)", output)
        assert shown and shown[-1].startswith("No book matches this filter"), \
            f"the emptied list said {shown}, not that the filter matches nothing"
        after = output[output.rfind("Empty list:"):]
        assert LISTING_PAGE_LOG.search(after), \
            f"setting the filter back to All did not list the books again:\n{after[-1500:]}"


def scenario_catalog_grid_cover_added_later() -> None:
    """A book the server lists without a cover costs no request, and once the server has
    its cover the next visit fetches it: the listing is read again, not kept."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    newest = server.catalog_page(page=1, size=1, format="epub", sort="recently_added")["items"][0]
    assert newest.get("hasCover"), f"the newest book {newest['id']} has no cover on the server"
    with sd_card(manifest) as fs:
        script = ";".join([*TO_RECENT_GRID, "20000:QUIT"])
        with server_editing_covers({newest["id"]}) as (url, thumbnails):
            fs.update_bookorbit(serverUrl=url)
            run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
            assert thumbnails, "the grid asked for no cover at all"
            assert newest["id"] not in thumbnails, "a book listed without a cover was asked for one"
        with server_editing_covers(set()) as (url, thumbnails):
            fs.update_bookorbit(serverUrl=url)
            run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
            assert newest["id"] in thumbnails, "the cover the server added was not fetched on the next visit"


def scenario_catalog_empty_listing_back() -> None:
    """An empty listing (a collection with no books) shows the no-entries error,
    and Back must climb out of it — the regression had the error screen's Back
    reload the very listing it was showing, forever. Proven by navigating onward
    after the error: Back lands on the row it left, the empty collection, and the
    non-empty collection above it still opens with its books."""
    manifest, _ = load_seed()
    collection = manifest["collection"]

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_COLLECTIONS,
            "14500:DOWN", "14900:CONFIRM",                # Zero Shelf (empty) -> error screen
            "17500:BACK",                                 # must climb back to the collection list,
            "19100:UP",                                   #   on Zero Shelf's row
            "19500:CONFIRM",                              # Integration Shelf -> its books
            "22500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        books = book_listings(fs.list_caches())
        assert any(c["total"] == 0 for c in books), "the empty collection was never opened"
        assert any(titles_match([i["title"] for i in c["items"]], collection["books"]) for c in books), \
            "navigation after the empty-listing error never reached the collection's books"


def scenario_catalog_libraries_browse() -> None:
    """Libraries is a browsable root section, like BookOrbit's own KOReader
    plugin: its listing carries each library's book count, and opening one lists
    that library's books (the query carries the library id in its cache key).
    Also proves the root's section counts: the dashboard fetch is cached with
    the listings. The seed has a single library holding every book."""
    manifest, books = load_seed()

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            *presses(11000, "DOWN", 10, step_ms=300), "13800:CONFIRM",  # root -> Libraries (last of Browse)
            "16500:CONFIRM",                              # the seeded library -> its books
            "19500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        counts = [c for c in caches if "totalBooks" in c]
        assert counts and counts[0]["totalBooks"] == len(books), \
            f"section counts never cached or wrong: {counts}"
        assert counts[0]["collections"] == 2, f"collections count wrong: {counts[0]}"
        facets = [c for c in caches if "hasNext" in c]
        library_rows = [i for c in facets for i in c["items"] if i["title"] == "Integration"]
        assert library_rows, f"the libraries listing never loaded: {facets}"
        # The per-library count comes from the server and covers every format, so
        # it includes the seeded audiobook-only book the listing itself hides.
        assert library_rows[0]["count"] == len(books) + 1, \
            f"library book count wrong: {library_rows[0]['count']} != {len(books) + 1}"
        scoped = [c for c in caches if c.get("key", "").split("|")[-1] != "" and "total" in c]
        assert scoped, "no book listing was fetched with a libraryId"
        assert scoped[0]["total"] == len(books), \
            f"library books total wrong: {scoped[0]['total']} != {len(books)}"


def scenario_catalog_smart_scopes_browse() -> None:
    """SmartScopes is a browsable root section, like BookOrbit's own KOReader
    plugin: its listing names each scope, and opening one lists the books the
    scope resolves to (the query carries the scope id in its cache key). The
    seeded scope selects the Integration Shelf's members, so its books are the
    collection's -- reached through a saved server-side filter rather than
    through collection membership."""
    manifest, _ = load_seed()
    scope = manifest["smart_scope"]

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            *presses(11000, "DOWN", 9, step_ms=280), "13450:CONFIRM",  # root -> SmartScopes (4th of Browse)
            "14500:CONFIRM",                              # the seeded scope -> its books
            "17500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        roots = [c for c in caches if "sections" in c]
        assert roots and any(s["id"] == "smart-scopes" for s in roots[0]["sections"]), \
            f"SmartScopes missing from the cached root: {roots}"
        counts = [c for c in caches if "totalBooks" in c]
        assert counts and counts[0]["smartScopes"] == 1, \
            f"the root's SmartScopes count is wrong: {counts}"
        facets = [c for c in caches if "hasNext" in c]
        assert any(i["title"] == scope["name"] for c in facets for i in c["items"]), \
            f"the SmartScopes listing never loaded: {facets}"
        books = book_listings(caches)
        assert books, "the scope's books were never listed"
        listed = [b["title"] for b in books[0]["items"]]
        expected = [(b["title"], Path(b["file"]).stem) for b in scope["books"]]
        assert titles_match(listed, scope["books"]), f"SmartScope books mismatch: {listed} != {expected}"


def scenario_catalog_hides_non_epub() -> None:
    """The catalog lists only books it can download: the audiobook-only record,
    which shares an EPUB's title and author, is absent, while the book holding
    both an EPUB and an audio file stays. The seed uploads the audiobook after
    the library and marks it as being read, so an unfiltered listing would show
    it first in Recently added and among Continue reading. The root's two book
    counts must match those EPUB listings, not the dashboard's all-format
    totals, and Continue reading lists only the books being read. Expected
    numbers come from the server's own filtered listings."""
    manifest, _ = load_seed()
    non_epub = manifest["non_epub"]
    server = sim_device(manifest)
    epub_total = server.catalog_page(size=1, format="epub")["total"]
    reading_total = server.catalog_page(size=1, format="epub", readStatus="reading")["total"]
    # Guards on the fixture itself: without these gaps the test proves nothing.
    assert server.catalog_page(size=1)["total"] > epub_total, "the seed holds no non-EPUB book"
    assert server.catalog_page(size=1, readStatus="reading")["total"] > reading_total, \
        "the seeded audiobook is not marked as being read"
    assert reading_total <= 20, "Continue reading no longer fits on one page; check whole pages"

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            "10600:DOWN",                              # shows the focus, on Continue reading
            "11000:CONFIRM",                           # root -> Continue reading (selected on entry)
            "14000:BACK",                              # back to the root
            "16000:DOWN", "16350:CONFIRM",             # Recently added (next row)
            "19500:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        counts = [c for c in caches if "totalBooks" in c]
        assert counts, "the root's section counts were never cached"
        assert counts[0]["totalBooks"] == epub_total, \
            f"All books count {counts[0]['totalBooks']} != {epub_total} EPUBs"
        assert counts[0]["inProgress"] == reading_total, \
            f"Continue reading count {counts[0]['inProgress']} != {reading_total} EPUBs being read"

        listings = listings_by_key(caches, 2, 4)  # (sort, readStatus)
        reading = listings.get(("recently_read", "reading"))
        recent = listings.get(("recently_added", ""))
        assert reading, f"Continue reading never listed with readStatus=reading: {sorted(listings)}"
        assert recent, f"Recently added was never listed: {sorted(listings)}"
        assert reading["total"] == reading_total, \
            f"Continue reading total {reading['total']} != {reading_total}"
        assert recent["total"] == epub_total, f"Recently added total {recent['total']} != {epub_total}"

        reading_ids = {i["id"] for i in reading["items"]}
        recent_ids = {i["id"] for i in recent["items"]}
        assert non_epub["audiobook_id"] not in reading_ids | recent_ids, \
            f"the audiobook-only {non_epub['audiobook_title']!r} is listed"
        assert non_epub["mixed_id"] in reading_ids, \
            f"the EPUB+audio {non_epub['mixed_title']!r} is missing from Continue reading"


def scenario_catalog_download_naming() -> None:
    """A catalog download lands where the account's KOReader file naming template
    says, folders created on the way, not under the "Title - Author.epub" this firmware
    used to hardcode. The server resolves the template per file and ships it as the
    file's devicePath, so the expected path is asked of the server rather than
    recomputed here: the test proves the firmware honours the answer. The download
    index records the book, read back in the layout docs/file-formats.md documents.

    Three runs on one card. The download runs in place and leaves no resume file behind. A second run proves that "On
    device" still counts the book, which it can only do from the download index. A
    third replaces the index with 135 other books, as if the file had been copied there:
    Confirm on the same row opens the copy without downloading it, and the index records
    it after the others."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # A configured download folder: the template's folders hang off it, and
        # neither it nor they exist on this card yet.
        first_book_script = ";".join([
            *TO_ALL_BOOKS,
            *download_from_detail(16000),                 # first book -> its details -> download
            "30000:QUIT",
        ])
        output = run_simulator(fs, input_script=first_book_script, choice="apply", timeout_s=90,
                               after_reboot_script="12000:QUIT")
        started = DOWNLOAD_STARTED.search(output)
        assert started, "the download did not start"
        assert "Downloading file" in output[started.end():], "the download did not run the transfer"
        assert not (fs.orbitink / "bookorbit_download.json").exists(), "the download was left to resume"

        # The book that was downloaded is the first row of the listing the browser
        # cached, so the expectation follows the device's own view of the catalog
        # instead of assuming how the server ordered it.
        caches = fs.list_caches()
        listings = book_listings(caches)
        assert listings and listings[0]["items"], f"no book listing was cached: {caches}"
        first = listings[0]["items"][0]
        epub = next(f for f in sim.catalog_book_detail(first["id"])["files"]
                    if f["format"].lower() == "epub")
        device_path = epub["devicePath"]
        assert "/" in device_path, \
            f"the seeded naming pattern should nest the book, got {device_path!r}"

        expected = fs.fs / "Downloads" / device_path
        downloaded = sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub"))
        assert expected.exists(), \
            f"{first['title']!r} did not download to {device_path!r}; EPUBs on the card: {downloaded}"
        assert expected.stat().st_size > 0, "the downloaded file is empty"
        # The legacy flat name must not appear beside it.
        assert downloaded == [f"Downloads/{device_path}"], \
            f"unexpected extra downloads: {downloaded}"
        index = fs.read_download_index()
        assert index == [(first["id"], f"/Downloads/{device_path}", expected.stat().st_size)], \
            f"download index does not record the download: {index}"

        # Second run on the same card: the offline "On device" category must still
        # find the book now that the template filed it two folders deep. The catalog
        # root counts it on entry, which is where the scan reports what it found.
        output = run_simulator(fs, input_script=CATALOG_ROOT, choice="apply", timeout_s=60)
        assert "Local scan: kind=on-device count=1" in output, \
            "'On device' did not find the downloaded book inside the template's folders"

        # Third run: the same file, as another app or a copy over USB would leave it at the
        # template's path, unknown to the index (here a full one of other books), so its row
        # is not marked. The details' "Download and read" finds it and opens it rather than
        # downloading it again, and the index records it after the books it already held.
        book_path = f"/Downloads/{device_path}"
        others = [(-1 - i, f"/Downloads/Older/Book {i}.epub", 10) for i in range(135)]
        fs.write_download_index(others, version=2)
        read_script = ";".join([*TO_ALL_BOOKS, "16000:CONFIRM", "21000:CONFIRM", "30000:QUIT"])
        output = run_simulator(fs, input_script=read_script, choice="apply", timeout_s=90,
                               after_reboot_script="6000:QUIT")
        assert not DOWNLOAD_STARTED.search(output), "the copy in place downloaded again"
        assert f"is already at {book_path}, opening it" in output, "Confirm did not find the copy in place"
        assert fs.read_download_index() == others + [
            (first["id"], book_path, expected.stat().st_size)], "the index did not record the copy after the others"
        state = json.loads((fs.orbitink / "state.json").read_text())
        assert state.get("openEpubPath") == book_path, "Confirm did not open the copy in place"


# A layout that files a series' books in a folder named after it and leaves the others in
# the download folder itself, with BookOrbit's optional segments (<...> drops out when a
# value inside it is empty).
SERIES_FOLDER_PATTERN = "<{series}/><{seriesIndex} - >{title}< - {subtitle}>< - {authors}>"


def scenario_catalog_download_series_folders() -> None:
    """With a naming template that files series in their own folder, a series book lands in
    <download folder>/<series>/ under its volume number, decimal included, and a book with no
    series lands in the download folder itself. The server renders the template; the test
    proves the firmware creates the series folder and keeps the standalone book out of one.

    Five runs on one card with /Books as the download folder: the first only lists All
    books, so the first row can be given a series (volume 2.5) before the second downloads
    it; the third downloads the second row, which has none; the fourth, with the download
    index replaced, proves Confirm still finds the series book in its folder and opens it;
    the fifth opens the Library, which files the book under the server's series and volume.
    The account's template and the book's series are put back afterwards."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)
    admin = AdminClient(BASE_URL)
    admin.login(manifest["user"]["username"], manifest["user"]["password"])
    pattern_url = admin.api("/koreader/file-naming-pattern")
    seeded_pattern = request_json("GET", pattern_url, admin._headers(), ok=(200,))["pattern"]

    with sd_card(manifest, download_folder="/Books") as fs:
        run_simulator(fs, input_script=";".join([*TO_ALL_BOOKS, "16000:QUIT"]), choice="apply", timeout_s=60)
        listings = book_listings(fs.list_caches())
        assert listings and len(listings[0]["items"]) >= 2, "All books did not list two books"
        first, second = listings[0]["items"][:2]
        series_book = admin.api(f"/books/{first['id']}/metadata")
        try:
            request_json("PATCH", series_book, admin._headers(),
                         {"seriesName": "Les Rois Maudits", "seriesIndex": "2.5"}, ok=(200,))
            request_json("PUT", pattern_url, admin._headers(), {"pattern": SERIES_FOLDER_PATTERN}, ok=(200,))

            def device_path(book: dict) -> str:
                return next(f["devicePath"] for f in sim.catalog_book_detail(book["id"])["files"]
                            if f["format"].lower() == "epub")

            in_series, standalone = device_path(first), device_path(second)
            assert in_series.startswith("Les Rois Maudits/02.5 - "), f"unexpected series path {in_series!r}"
            assert "/" not in standalone, f"a book with no series should not get a folder: {standalone!r}"

            for presses_before, path in (([], in_series), (["15000:DOWN"], standalone)):
                script = ";".join([*TO_ALL_BOOKS, *presses_before, *download_from_detail(16000), "30000:QUIT"])
                output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                                       after_reboot_script="12000:QUIT")
                assert DOWNLOAD_STARTED.search(output), f"the download of {path!r} did not start"
                target = fs.fs / "Books" / path
                assert target.exists() and target.stat().st_size > 0, \
                    f"{path!r} is missing; EPUBs on the card: " \
                    f"{sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob('*.epub'))}"
            assert (fs.fs / "Books" / "Les Rois Maudits").is_dir(), "the series folder was not created"
            downloaded = sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub"))
            assert downloaded == sorted([f"Books/{in_series}", f"Books/{standalone}"]), \
                f"unexpected downloads: {downloaded}"
            # The download index knows where the series book went, so lists mark it present.
            series_path = f"/Books/{in_series}"
            index = fs.read_download_index()
            assert (first["id"], series_path, (fs.fs / "Books" / in_series).stat().st_size) in index, \
                f"the index does not record the series book: {index}"
            # Without the index (lost, or the book copied there by another means), Confirm still
            # finds the book in its series folder through the book's details and opens it rather
            # than downloading a second copy with its own progress.
            fs.write_download_index([(-1, "/Books/Other.epub", 10)], version=2)
            script = ";".join([*TO_ALL_BOOKS, *download_from_detail(16000), "30000:QUIT"])
            output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                                   after_reboot_script="6000:QUIT")
            assert not DOWNLOAD_STARTED.search(output), "the series book downloaded again without the index"
            assert f"is already at {series_path}, opening it" in output, \
                "Confirm did not find the series book in its folder"
            # The Library files the series book under BookOrbit's series and volume, which its EPUB
            # does not carry, and leaves the standalone book alone.
            output = run_simulator(fs, input_script="5000:TAP:213,728;12000:QUIT", choice="apply", timeout_s=60)
            assert f"Series from the book's source for {series_path}: Les Rois Maudits, volume 2.5" in output, \
                "the Library did not take the series BookOrbit gave the book"
            assert f"Series from the book's source for /Books/{standalone}" not in output, \
                "the standalone book got a series"
        finally:
            request_json("PUT", pattern_url, admin._headers(), {"pattern": seeded_pattern}, ok=(200,))
            request_json("PATCH", series_book, admin._headers(), {"seriesName": None, "seriesIndex": None},
                         ok=(200,))


# BookOrbit's per-device templates: one for books in a series, one for the others.
# Authors in <...> as well: a book with none (every seeded book here) gets no dangling " -".
DEVICE_SERIES_PATTERN = "<{series}/><{seriesIndex} - >{title}< - {subtitle}>< - {authors}>"
DEVICE_STANDALONE_PATTERN = "{title}< - {authors}>"
# Five template folders under /Books: one more than the Library's scan depth leaves.
DEVICE_DEEP_SERIES_PATTERN = "Series/{series}/Volume/{seriesIndex}/Files/{title}"


def scenario_catalog_download_device_series_patterns() -> None:
    """The series and standalone templates BookOrbit keeps per device (KOReader settings of
    the device) place catalog downloads like the account template does: a series book in
    <download folder>/<series>/, a book with no series in the download folder itself. A
    template nesting deeper than the Library scans loses its deepest folders, so the book
    still appears in the Library.

    On a first card, the first run lists All books so the first row can be given a series
    (volume 2.5); the next two download the first and second rows. On a second card, with a
    template five folders deep under /Books, the series book lands four folders down and the
    Library files it under its series. The device's templates and the book's series are
    cleared afterwards."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)
    admin = AdminClient(BASE_URL)
    admin.login(manifest["user"]["username"], manifest["user"]["password"])
    device_pattern_url = admin.api(f"/koreader/devices/{SIM_DEVICE_ID}/file-naming-pattern")

    def set_device_patterns(series_pattern: str) -> None:
        request_json("PUT", device_pattern_url, admin._headers(),
                     {"pattern": "", "seriesPattern": series_pattern,
                      "standalonePattern": DEVICE_STANDALONE_PATTERN}, ok=(200,))

    def device_path(book: dict) -> str:
        return next(f["devicePath"] for f in sim.catalog_book_detail(book["id"])["files"]
                    if f["format"].lower() == "epub")

    def download(fs, presses_before: list[str], path: str) -> None:
        script = ";".join([*TO_ALL_BOOKS, *presses_before, *download_from_detail(16000), "30000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script="12000:QUIT")
        assert DOWNLOAD_STARTED.search(output), f"the download of {path!r} did not start"

    def epubs(fs) -> list[str]:
        return sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub"))

    series_book = None
    try:
        with sd_card(manifest, download_folder="/Books") as fs:
            run_simulator(fs, input_script=";".join([*TO_ALL_BOOKS, "16000:QUIT"]), choice="apply", timeout_s=60)
            listings = book_listings(fs.list_caches())
            assert listings and len(listings[0]["items"]) >= 2, "All books did not list two books"
            first, second = listings[0]["items"][:2]
            series_book = admin.api(f"/books/{first['id']}/metadata")
            request_json("PATCH", series_book, admin._headers(),
                         {"seriesName": "Les Rois Maudits", "seriesIndex": "2.5"}, ok=(200,))
            set_device_patterns(DEVICE_SERIES_PATTERN)

            # The rows are the books the device listed, by id: the first is given a series, the
            # second must have none of its own on the server.
            second_detail = sim.catalog_book_detail(second["id"])
            assert not second_detail.get("seriesName"), f"the second row has a series: {second_detail}"
            in_series, standalone = device_path(first), device_path(second)
            assert in_series.startswith("Les Rois Maudits/02.5 - "), f"unexpected series path {in_series!r}"
            # The account template files books in folders: no folder means the device's
            # standalone template applied.
            assert "/" not in standalone and standalone.startswith(second_detail["title"]) \
                and not standalone.endswith(" -.epub"), f"the standalone template was not applied: {standalone!r}"
            download(fs, [], in_series)
            download(fs, ["15000:DOWN"], standalone)
            assert epubs(fs) == sorted([f"Books/{in_series}", f"Books/{standalone}"]), \
                f"unexpected downloads: {epubs(fs)}"

        with sd_card(manifest, download_folder="/Books") as fs:
            set_device_patterns(DEVICE_DEEP_SERIES_PATTERN)
            deep = device_path(first)
            assert deep.count("/") == 5, f"the server did not render five folders: {deep!r}"
            folders = deep.split("/")
            kept = "/".join(folders[:4] + folders[5:])
            download(fs, [], deep)
            assert epubs(fs) == [f"Books/{kept}"], f"the deepest folder was not shed: {epubs(fs)}"
            output = run_simulator(fs, input_script="5000:TAP:213,728;12000:QUIT", choice="apply", timeout_s=60)
            assert f"Series from the book's source for /Books/{kept}: Les Rois Maudits, volume 2.5" in output, \
                "the Library did not index the book at the deepest level it scans"
    finally:
        request_json("DELETE", device_pattern_url, admin._headers(), ok=(200,))
        if series_book:
            request_json("PATCH", series_book, admin._headers(), {"seriesName": None, "seriesIndex": None},
                         ok=(200,))


def scenario_catalog_download_resumes() -> None:
    """A book download the connection drops resumes where it stopped instead of starting
    over, and only fails after three attempts in a row that bring nothing more; what it got
    stays on the card for the next download of that book. BookOrbit's KOReader route serves
    byte ranges only when the download names the delivery variant the book's details give,
    so every request must name it. A stand-in for the server breaks the connection.

    Four runs. On a first card, four attempts in a row are cut after 2000 bytes: each later
    one asks for the rest (Range) of the version it started (If-Range, the first answer's
    ETag) and gets it (206), four failed attempts where three used to end the download, and
    the fifth completes the book, byte for byte the server's file. On a second card, which
    holds another book's unfinished download: the first attempt is cut after 3000 bytes and
    the next three get no answer, so the download fails, with the 3000 bytes and their ETag
    kept and the other book's bytes gone. The next download resumes them and the reader is
    killed mid-transfer, as a reset or a flat battery would stop it. The last one resumes
    from where that left off and completes the book, leaving nothing staged behind."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)
    script = ";".join([*TO_ALL_BOOKS, *download_from_detail(16000), "30000:QUIT"])
    staging = Path(".orbitink") / "xfer" / "http-download"

    def staged(fs: SimFs) -> dict[str, int]:
        root = fs.fs / staging
        return {p.relative_to(root).as_posix(): p.stat().st_size for p in root.rglob("*") if p.is_file()}

    def books(fs: SimFs) -> list[Path]:
        return [p for p in fs.fs.rglob("*.epub") if staging not in p.relative_to(fs.fs).parents]

    def resumed(d: dict, offset: int, etag: str) -> bool:
        return d["range"] == f"bytes={offset}-" and d["if_range"] == etag and d["status"] == 206

    with server_cutting_downloads([2000] * 4) as (url, downloads), sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=url)
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=120,
                               after_reboot_script="15000:QUIT")
        assert DOWNLOAD_STARTED.search(output), "the download did not start"
        first = book_listings(fs.list_caches())[0]["items"][0]
        epub = next(f for f in sim.catalog_book_detail(first["id"])["files"] if f["format"].lower() == "epub")
        variant = epub["downloadVariant"]
        assert len(downloads) == 5, f"expected 4 cut attempts and a complete one: {downloads}"
        assert all(d["path"].endswith(f"/download?variant={variant}") for d in downloads), \
            f"a download did not name its variant {variant!r}: {[d['path'] for d in downloads]}"
        whole = downloads[0]
        assert whole["range"] is None and whole["status"] == 200 and whole["etag"], \
            f"the first attempt should fetch the whole file under an ETag: {whole}"
        for attempt, d in enumerate(downloads[1:], start=1):
            assert resumed(d, 2000 * attempt, whole["etag"]), f"attempt {attempt + 1} did not resume: {d}"
        assert "Download attempt 4 failed" in output and "Download attempt 5 failed" not in output, \
            "the download did not keep going while it progressed"
        assert [p.read_bytes() for p in books(fs)] == [whole["body"]], "the resumed book differs from the server's file"
        assert not staged(fs) and not (fs.orbitink / "bookorbit_partial.json").exists(), \
            "a completed download left its staged bytes or their record"

    with sd_card(manifest) as fs:
        record = fs.orbitink / "bookorbit_partial.json"
        other = fs.fs / staging / "Other" / "Book.epub"
        other.parent.mkdir(parents=True)
        other.write_bytes(b"x" * 100)
        record.write_text(json.dumps({"fileId": -5, "path": "/Other/Book.epub", "variant": "original",
                                      "validator": '"another-book"'}))

        with server_cutting_downloads([3000, DROP, DROP, DROP]) as (url, downloads):
            fs.update_bookorbit(serverUrl=url)
            output = run_simulator(fs, input_script=script, choice="apply", timeout_s=120,
                                   after_reboot_script="15000:QUIT")
        whole = downloads[0]
        assert whole["status"] == 200 and whole["etag"] and len(downloads) == 4, \
            f"expected a cut answer, then three attempts without one: {downloads}"
        assert all(d["range"] == "bytes=3000-" and d["if_range"] == whole["etag"] for d in downloads[1:]), \
            f"the attempts after the cut did not ask for the rest: {downloads[1:]}"
        assert "3 in a row without progress)" in output, "the third attempt without progress did not end it"
        assert not books(fs), "the failed download left a book"
        assert list(staged(fs).values()) == [3000], f"the 3000 bytes received were not kept alone: {staged(fs)}"
        kept = json.loads(record.read_text())
        epub = next(f for f in sim.catalog_book_detail(
            book_listings(fs.list_caches())[0]["items"][0]["id"])["files"] if f["format"].lower() == "epub")
        assert (kept["fileId"], kept["variant"], kept["validator"]) == (
            epub["id"], epub["downloadVariant"], whole["etag"]), f"the kept bytes' record is wrong: {kept}"

        # Killed while the answer hangs: the reader never sees the transfer end.
        with server_cutting_downloads([stall(2000)]) as (url, downloads):
            fs.update_bookorbit(serverUrl=url)
            output = run_simulator(fs, input_script=script, choice="apply", timeout_s=45)
        assert "Resuming the 3000 bytes an earlier download of this book kept" in output, \
            "the kept bytes were not picked up"
        assert len(downloads) == 1 and resumed(downloads[0], 3000, whole["etag"]), \
            f"the download did not resume the kept bytes: {downloads}"
        assert list(staged(fs).values()) == [5000], f"the bytes received before the reset were lost: {staged(fs)}"

        with server_cutting_downloads([]) as (url, downloads):
            fs.update_bookorbit(serverUrl=url)
            run_simulator(fs, input_script=script, choice="apply", timeout_s=120, after_reboot_script="15000:QUIT")
        assert len(downloads) == 1 and resumed(downloads[0], 5000, whole["etag"]), \
            f"the download after the reset did not resume: {downloads}"
        assert [p.read_bytes() for p in books(fs)] == [whole["body"]], "the resumed book differs from the server's file"
        assert not staged(fs) and not record.exists(), "the completed download left its staged bytes or their record"


def scenario_catalog_book_actions() -> None:
    """A catalog book's action menu, opened by holding Confirm, and what Confirm does
    once the book is on the device. Four runs on one card, each on the first book of
    All books: the menu's single Download entry downloads it; the on-device menu's
    Re-download replaces it in place, keeping its reading progress; a plain Confirm
    then opens it instead of downloading it again; and the menu's Delete removes it
    along with its cache."""
    manifest, _ = load_seed()
    sim = sim_device(manifest)
    hold_first_book = "16000:CONFIRM:1500"  # past the 1 s threshold: opens the menu
    # The menu logs the FileBrowserAction it returns: without that, a hold that
    # simply downloaded on release (the old behaviour) would pass steps 1 and 2.
    action_download, action_redownload, action_delete = 65, 66, 0  # FileBrowserActionActivity.h
    # A download restarts into a boot of its own, which drops the first script: this one
    # ends that boot.
    after_download = "12000:QUIT"

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # 1. Not on the device: the menu holds Download only, selected by default.
        script = ";".join(TO_ALL_BOOKS + [hold_first_book, "18500:CONFIRM", "26500:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script=after_download)
        caches = fs.list_caches()
        listings = book_listings(caches)
        assert listings and listings[0]["items"], f"no book listing was cached: {caches}"
        first = listings[0]["items"][0]
        assert f"Book action {action_download} on book {first['id']}" in output, \
            "holding Confirm did not offer Download from the book's menu"
        epub = next(f for f in sim.catalog_book_detail(first["id"])["files"]
                    if f["format"].lower() == "epub")
        sim_path = f"/Downloads/{epub['devicePath']}"
        book = fs.path(sim_path)
        assert book.exists(), \
            f"the menu's Download did not fetch {first['title']!r} to {sim_path!r}"
        original = book.read_bytes()

        # 2. On the device: Re-download (second entry) replaces the file where it is.
        # Damage it without changing its size (the download index checks the size, so
        # the book stays recognised as on the device), and give it reading progress.
        damaged = bytearray(original)
        damaged[-64:] = bytes(64)
        book.write_bytes(bytes(damaged))
        write_progress_bin(fs.progress_file(sim_path), 3, 2, 10)
        script = ";".join(TO_ALL_BOOKS + [hold_first_book, "18500:DOWN", "18900:CONFIRM", "27000:QUIT"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script=after_download)
        assert f"Book action {action_redownload} on book {first['id']}" in output, \
            "the on-device menu's second entry is not Re-download"
        assert book.read_bytes() == original, "Re-download did not replace the damaged file"
        epubs = sorted(p.relative_to(fs.fs).as_posix() for p in fs.fs.rglob("*.epub*"))
        assert epubs == [sim_path.lstrip("/")], f"Re-download left other files behind: {epubs}"
        kept = read_progress_bin(fs.progress_file(sim_path))
        assert kept and (kept["spine"], kept["page"]) == (3, 2), \
            f"Re-download lost the book's reading progress: {kept}"

        # 3. A plain Confirm opens the on-device book. The catalog persists the path and
        # silent-restarts into the reader; synthetic input does not survive that
        # restart, so the run ends on the timeout.
        script = ";".join(TO_ALL_BOOKS + ["16000:CONFIRM"])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=30)
        assert "Downloading file" not in output, "Confirm downloaded an on-device book again"
        state = json.loads((fs.orbitink / "state.json").read_text())
        assert state.get("openEpubPath") == sim_path, \
            f"Confirm did not open {sim_path!r}: state={state}"
        assert book.read_bytes() == original, "opening the book changed the file"

        # 4. Delete (third entry), then confirm (Cancel is preselected). Boot to home
        # again first: the reader left the book open and on the recent list, which
        # would reshape the home screen the navigation counts on.
        for name in ("state.json", "state.bin", "recent.json", "recent.bin"):
            (fs.orbitink / name).unlink(missing_ok=True)
        script = ";".join(TO_ALL_BOOKS + [
            hold_first_book, "18500:DOWN", "18850:DOWN", "19200:CONFIRM",
            "21000:DOWN", "21400:CONFIRM",
            "23500:QUIT",
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=60)
        assert f"Book action {action_delete} on book {first['id']}" in output, \
            "the on-device menu's third entry is not Delete"
        assert not book.exists(), "Delete left the book on the card"
        assert not fs.epub_cache_dir(sim_path).exists(), "Delete left the book's cache behind"


def scenario_catalog_deep_listing() -> None:
    """Issue #96: a long listing keeps only a window of pages in memory, its rows
    still numbered from the top of the listing. Walks All books down to its fourth
    page with Next presses, then walks back up with Previous presses, and downloads
    the book selected there. Proves that the rows in memory never exceed three pages,
    that walking back reloads an earlier page in front of the window from the list
    cache, and that the download fetched the book the selection was on. Asserted
    through the firmware's per-page log line."""
    manifest, _ = load_seed()
    window_rows = 3 * 20  # BookOrbitCatalogWindow::MAX_PAGES + the page on its way in, of PAGE_SIZE rows

    with sd_card(manifest, download_folder="/Downloads") as fs:
        # 72 Next presses aim at row 72, on page 4. A press that lands while a page
        # loads can be missed, so the assertions follow the book the log names.
        down = presses(16000, "DOWN", 72, step_ms=400)
        # 45 Previous presses walk back past the window's first row.
        script = [*TO_ALL_BOOKS, *down, *presses(46000, "UP", 45, step_ms=400), *download_from_detail(66000), "80000:QUIT"]
        output = run_simulator(fs, input_script=";".join(script), choice="apply", timeout_s=120)

        marker = DOWNLOAD_STARTED.search(output)
        assert marker, "the deep listing's download did not start"
        before, resumed = output[:marker.start()], output[marker.end():]

        loads = [(int(p), source, int(rows), int(start)) for p, source, rows, start in LISTING_PAGE_LOG.findall(output)]
        assert loads, "no listing page load was logged"
        assert max(rows for _, _, rows, _ in loads) <= window_rows, \
            f"more than {window_rows} rows were kept in memory: {loads}"
        browsed = [(p, start) for p, _, _, start in LISTING_PAGE_LOG.findall(before)]
        assert any(int(p) >= 4 for p, _ in browsed), f"browsing never reached page 4: {browsed}"
        assert any(int(start) > 0 for _, start in browsed), f"no page ever left the window: {browsed}"

        # The selected book, found by its row in the listing the device cached.
        pages = sorted((c for c in book_listings(fs.list_caches()) if c["total"] > 60), key=lambda c: c["page"])
        listing = [item for page in pages for item in page["items"]]
        book_id = int(marker.group(1))
        row = next((i for i, item in enumerate(listing) if item["id"] == book_id), None)
        assert row is not None, f"the downloaded book {book_id} is not in the listing"

        # The path as the firmware sanitized the server's devicePath (a seeded book can
        # have no author, which leaves an empty folder name the firmware drops).
        landed = re.search(r"Downloading file \d+ -> (\S.*?) \(free=", resumed)
        assert landed and fs.path(landed.group(1)).exists(), "the selected book was not downloaded"

        # Walking back: once the window had moved down the listing, a page from the
        # cache came back in front of it.
        deepest = max(range(len(browsed)), key=lambda i: int(browsed[i][1]))
        walked_back = [(p, source, start) for p, source, _, start in LISTING_PAGE_LOG.findall(before)][deepest + 1:]
        assert any(source == "cache" and int(start) < int(browsed[deepest][1]) for _, source, start in walked_back), \
            f"walking back never put an earlier page in front of the window: {walked_back}"


def scenario_catalog_sort_filter() -> None:
    """All books is sorted by date added (the header's sort icon), its direction flipped (the sort control, then
    the picker's first row) and filtered to the books being read (the header's
    filter icon). Each change refetches the listing with the
    server doing the work, so the rows must be the server's own answer to the same
    query. The first book of the result is then downloaded. The steps run in
    that order so that losing any part of the query on the way shows: a lost sort or
    direction misses the cache, a lost filter brings back a full page of All books.
    Sorted by date because the seeded books carry no title, author or series
    metadata, which leaves those orders to the book id both ways."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    newest = [i["id"] for i in server.catalog_page(format="epub", sort="recently_added")["items"]]
    oldest = [i["id"] for i in server.catalog_page(format="epub", sort="recently_added", order="asc")["items"]]
    reading = server.catalog_page(format="epub", sort="recently_added", order="asc", readStatus="reading")
    reading_ids = [i["id"] for i in reading["items"]]
    all_total = server.catalog_page(size=1, format="epub")["total"]
    # Guards on the fixture itself: an order or a filter that changes nothing proves nothing.
    assert newest != oldest, "flipping the date order changed nothing"
    assert 1 < reading["total"] < min(all_total, 20), \
        f"the reading books do not narrow All books to less than a page: {reading['total']}"

    with sd_card(manifest, download_folder="/Downloads") as fs:
        script = ";".join([
            *TO_ALL_BOOKS,
            # A picker opened by touch: the first key press only shows where the focus is.
            f"16500:{LIST_SORT}",                         # sort picker, on Title
            "17000:UP", "17400:UP", "17800:CONFIRM",                  # -> Date Added, newest first
            f"20500:{LIST_SORT}",                         # sort picker, on Date Added
            # past Download Missing (lot 2a) and List View -> the direction row
            *presses(21000, "UP", 4), "22900:CONFIRM",
            f"24500:{LIST_FILTER}",                       # filter picker, on All
            "25000:DOWN", "25400:DOWN", "25800:DOWN", "26200:CONFIRM",  # -> Reading
            *download_from_detail(29000),                 # the first book -> its details -> download
            "45000:QUIT",                                 # only reached if no restart dropped it
        ])
        output = run_simulator(fs, input_script=script, choice="apply", timeout_s=90,
                               after_reboot_script="15000:QUIT")

        listings = listings_by_key(fs.list_caches(), 2, 5)  # (sort, readStatus, order)
        expected = {
            ("recently_added", "", ""): newest,
            ("recently_added", "", "asc"): oldest,
            ("recently_added", "reading", "asc"): reading_ids,
        }
        for key, ids in expected.items():
            assert key in listings, f"never listed sort={key[0]} readStatus={key[1]!r} order={key[2]!r}: {sorted(listings)}"
            assert [i["id"] for i in listings[key]["items"]] == ids, f"the {key} listing is not the server's"
        assert listings[("recently_added", "reading", "asc")]["total"] == reading["total"], \
            "the filtered listing's total is not the server's"

        marker = DOWNLOAD_STARTED.search(output)
        assert marker, "the sorted listing's download did not start"
        assert int(marker.group(1)) == reading_ids[0], \
            f"downloaded book {marker.group(1)}, not the first of the filtered listing ({reading_ids[0]})"
        resumed = output[marker.end():]
        assert re.search(r"Downloading file \d+ -> ", resumed), "the book was never downloaded"


def scenario_catalog_sections_and_shelf() -> None:
    """The data behind the catalog's list sections and its Want to Read shelf. All
    books (sorted by title) keeps, with its first page, where each letter starts, as
    the server ranks it; Recently added keeps each book's date added for its day
    headings. Two books marked want to read put a Want to Read row after the server's
    sections, which lists the server's own shelf. The headings themselves are drawn
    from this data and are checked on screen, not here."""
    manifest, books = load_seed()
    server = sim_device(manifest)
    marked = mark_want_to_read(server, books)
    letters = server.catalog_page(format="epub", sort="title", buckets="true", size=1)["buckets"]
    shelf_ids = want_to_read_epubs(server)
    assert set(marked) <= set(shelf_ids), f"the marked books are not on the shelf: {shelf_ids}"

    with sd_card(manifest) as fs:  # no open book: boots to home
        script = ";".join([
            *TO_CATALOG,
            "13000:DOWN", "13400:CONFIRM",                # Recently added (next row)
            # Back returns to the root; its "…" opens the sections list again, without focus.
            "16500:BACK", "18500:TAP:500,82",
            *presses(20000, "DOWN", 3), "21500:CONFIRM",  # -> All books (3rd)
            "25000:BACK", "27000:TAP:500,82",
            *presses(28500, "DOWN", 4), "30500:CONFIRM",  # -> Want to Read (4th)
            "34000:QUIT",
        ])
        run_simulator(fs, input_script=script, choice="apply", timeout_s=60)

        caches = fs.list_caches()
        counts = [c for c in caches if "totalBooks" in c]
        assert counts and counts[0]["wantToRead"] == len(shelf_ids), \
            f"Want to Read count {counts and counts[0].get('wantToRead')} != {len(shelf_ids)} shelved EPUBs"
        listings = listings_by_key(caches, 1, 6)  # (page, sort, readStatus, order, shelf)
        by_title = listings.get(("1", "title", "", "", ""))
        assert by_title, f"All books was never listed: {sorted(listings)}"
        assert [[b["key"], b["index"]] for b in letters] == by_title.get("letters"), \
            f"letters {by_title.get('letters')} != the server's {letters}"
        recent = listings.get(("1", "recently_added", "", "", ""))
        assert recent and all(i.get("addedAt", 0) > 0 for i in recent["items"]), \
            "Recently added rows carry no date added"
        listed = listings.get(("1", "", "", "", "want-to-read"))
        assert listed, f"the Want to Read shelf was never listed: {sorted(listings)}"
        assert [i["id"] for i in listed["items"]] == shelf_ids, \
            f"shelf {[i['id'] for i in listed['items']]} != the server's {shelf_ids}"


def cover_version(updated_at: str) -> str:
    """The cover version in BookOrbit Home's and the catalog's cover file names: FNV-1a of
    the book's updatedAt (BookOrbitCatalogClient hashText), as 8 hex digits."""
    value = 2166136261
    for byte in updated_at.encode():
        value = ((value ^ byte) * 16777619) & 0xFFFFFFFF
    return f"{value:08x}"


THUMBNAIL_GET = re.compile(r"GET: \S+/plugin/catalog/books/(\d+)/thumbnail")
# The BookOrbit tab from Home, then the R3 root, where the shelf covers load.
# All books, by title: the sort picker's Download missing books, two rows above Title.
DOWNLOAD_MISSING = [*TO_ALL_BOOKS, f"16500:{LIST_SORT}", *presses(17000, "UP", 3), "18800:CONFIRM"]
BATCH_END = re.compile(r"Download missing books: (\d+) downloaded, (\d+) failed(.*)")


def scenario_catalog_download_missing_whole_list() -> None:
    """Download missing books fetches the whole listing in one run, however long: one run used
    to stop at 30 books. Here 130 books, over seven pages of the server; one the server refuses
    is asked for once, counted as failed, and the run goes on. A second run on the same card
    asks for that one alone."""
    manifest, _ = load_seed()
    count, refused = 130, 40
    with server_listing_copies(count, refused={refused}) as (url, asked), sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=url)
        for run, (expected, quit_at) in enumerate((([*range(count)], 60000), ([refused], 30000))):
            asked.clear()
            output = run_simulator(fs, input_script=";".join([*DOWNLOAD_MISSING, f"{quit_at}:QUIT"]),
                                   choice="apply", timeout_s=150)
            assert f"{len(expected)} of {count} listed books to fetch" in output, f"run {run + 1}: wrong list"
            # A 404 is asked for twice by the request itself, as any catalog request that fails.
            assert sorted(set(asked)) == expected, f"run {run + 1} asked for {asked}"
            end = BATCH_END.search(output)
            assert end and end.groups()[:2] == (str(len(expected) - 1), "1"), f"run {run + 1} ended with {end}"
            assert asked.count(refused) <= 2, f"the refused book was asked for {asked.count(refused)} times"
            assert len(list((fs.fs / "Copies").glob("*.epub"))) == count - 1, "a book is missing from the card"


def scenario_catalog_download_missing_server_lost() -> None:
    """A run of Download missing books ends soon after the server stops answering, instead of
    trying each remaining book in turn, and the next run fetches the rest."""
    manifest, _ = load_seed()
    count, lost = 40, 5
    with sd_card(manifest) as fs:
        with server_listing_copies(count, silent_from=lost) as (url, asked):
            fs.update_bookorbit(serverUrl=url)
            output = run_simulator(fs, input_script=";".join([*DOWNLOAD_MISSING, "60000:QUIT"]), choice="apply",
                                   timeout_s=150)
            end = BATCH_END.search(output)
            assert end and end.groups() == (str(lost), "3", ", no answer from the server"), f"ended with {end}"
            assert max(asked) == lost + 2, f"the run went on to book {max(asked)}"
        assert len(list((fs.fs / "Copies").glob("*.epub"))) == lost, "the books received are not all on the card"


def scenario_catalog_download_missing_cancel() -> None:
    """Back during a run of Download missing books ends it there: the books already received
    stay on the card and no other is asked for."""
    manifest, _ = load_seed()
    count = 300
    with server_listing_copies(count) as (url, asked), sd_card(manifest) as fs:
        fs.update_bookorbit(serverUrl=url)
        output = run_simulator(fs, input_script=";".join([*DOWNLOAD_MISSING, "24000:BACK", "35000:QUIT"]),
                               choice="apply", timeout_s=90)
        end = BATCH_END.search(output)
        assert end and end.group(3) == ", cancelled", f"ended with {end}"
        received = int(end.group(1))
        assert 0 < received < count and len(asked) <= received + 1, f"{received} received, {len(asked)} asked for"
        assert len(list((fs.fs / "Copies").glob("*.epub"))) == received, "a received book is not on the card"


TO_CATALOG_ROOT = ";".join([TO_CATALOG[0], "12000:QUIT"])


def scenario_catalog_recent_shelf_covers() -> None:
    """The catalog root keeps the first three Recently added books' covers for the BookOrbit
    page's rows: a book with a cover gets its thumbnail fetched and decoded at the row's size, under the cover
    version BookOrbit Home names it by (a hash of the book's updatedAt). A second visit,
    with the covers on the card, fetches nothing again."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    newest = server.catalog_page(page=1, size=1, format="epub", sort="recently_added")["items"][0]
    assert newest.get("hasCover"), f"the newest seeded book has no cover: {newest}"
    stem = f"{newest['id']}_{cover_version(newest['updatedAt'])}"

    with sd_card(manifest) as fs:  # no open book: boots to home
        output = run_simulator(fs, input_script=TO_CATALOG_ROOT, choice="apply", timeout_s=60)
        covers = fs.orbitink / "bookorbit_home"
        decoded = sorted(covers.glob(f"{stem}_*x*.bmp")) if covers.is_dir() else []
        assert decoded, f"the shelf cover {stem} was not decoded:\n{output[-2000:]}"
        assert decoded[0].read_bytes()[:2] == b"BM", f"{decoded[0].name} is not a BMP"
        assert not list(covers.glob("*.part")), "a decode left its temporary file"
        assert (covers / f"{stem}.jpg").is_file(), "the fetched thumbnail was not kept for other sizes"
        asked = THUMBNAIL_GET.findall(output)
        assert asked[0] == str(newest["id"]) and len(set(asked)) == len(asked) <= 3, \
            f"thumbnail requests {asked}: not the first books, once each"
        assert "Catalog cover of book" not in output, f"a shelf cover failed:\n{output[-2000:]}"

        before = {p.name: p.stat().st_mtime_ns for p in covers.iterdir()}
        output = run_simulator(fs, input_script=TO_CATALOG_ROOT, choice="apply", timeout_s=60)
        assert not THUMBNAIL_GET.findall(output), f"the second visit fetched {THUMBNAIL_GET.findall(output)}"
        after = {p.name: p.stat().st_mtime_ns for p in covers.iterdir()}
        changed = [name for name in before if after.get(name) != before[name]]
        assert not changed, f"the second visit rewrote covers already on the card: {changed}"


def scenario_catalog_shelf_coverless_book() -> None:
    """A shown Recently added book the server says has no cover keeps the frame without a
    thumbnail request, and the list cache keeps that it has none."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    shelf = server.catalog_page(page=1, size=3, format="epub", sort="recently_added")["items"]
    newest = shelf[0]
    with sd_card(manifest) as fs, server_editing_covers({book["id"] for book in shelf}) as (url, thumbnails):
        fs.update_bookorbit(serverUrl=url)
        output = run_simulator(fs, input_script=TO_CATALOG_ROOT, choice="apply", timeout_s=60)
        assert "plugin/catalog/root" in output, f"the catalog root never loaded:\n{output[-2000:]}"
        assert thumbnails == [], f"thumbnails requested for a book without a cover: {thumbnails}"
        covers = fs.orbitink / "bookorbit_home"
        kept = sorted(p.name for p in covers.glob(f"{newest['id']}_*")) if covers.is_dir() else []
        assert not kept, f"cover files for a book without a cover: {kept}"
        recent = listings_by_key(fs.list_caches(), 1, 6).get(("1", "recently_added", "", "", ""))
        assert recent, "Recently added was never cached"
        item = next(i for i in recent["items"] if i["id"] == newest["id"])
        assert item.get("cover") is False, f"the cache lost that the book has no cover: {item}"


def scenario_catalog_shelf_cover_failure_not_retried() -> None:
    """A thumbnail transfer that fails on the connection is not tried again during the
    visit: each try could hold the screen up to a connection timeout. The frame stays."""
    manifest, _ = load_seed()
    server = sim_device(manifest)
    newest = server.catalog_page(page=1, size=1, format="epub", sort="recently_added")["items"][0]
    with sd_card(manifest) as fs, server_editing_covers(set(), drop_thumbnails=True) as (url, thumbnails):
        fs.update_bookorbit(serverUrl=url)
        # 16 s on the root: room for the two 5 s retries a heap wait gets.
        output = run_simulator(fs, input_script=";".join([TO_CATALOG[0], "21000:QUIT"]), choice="apply",
                               timeout_s=60)
        assert thumbnails == [newest["id"]], f"thumbnail requests {thumbnails} != one try of {newest['id']}"
        assert "Catalog cover of book" in output, "the failed transfer was not logged"
        covers = fs.orbitink / "bookorbit_home"
        kept = sorted(p.name for p in covers.glob(f"{newest['id']}_*")) if covers.is_dir() else []
        assert not kept, f"a failed transfer left files: {kept}"
