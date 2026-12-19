"""The library sync: what BookOrbit hears about the books other than the open one, from the
sleep sync and from the BookOrbit page's Sync (BookOrbitLibrarySync)."""

from __future__ import annotations

import json
import struct
import time
from pathlib import Path

from formats import write_progress_bin
from server import FRESH_BOOK, load_seed, peer_device
from sim import HOME_TILE_SYNC, LIBRARY, SIM_DEVICE_ID, SimFs, run_simulator, sd_card, sleep_sync

STATS_QUEUE = "bookorbit_stats.bin"
STATS_MAGIC = b"BOQ1"
STATS_EVENT = struct.Struct("<IIHHHBB")  # BookOrbitStatEvent


def place_book(fs: SimFs, book: dict) -> str:
    """A library book on the card under /books, not open. Returns its SD path."""
    sim_path = f"/books/{Path(book['file']).name}"
    fs.place(LIBRARY / book["file"], sim_path)
    return sim_path


def write_recents(fs: SimFs, books: list[tuple[str, dict]]) -> None:
    """Recent books, most recent first (RecentBooksStore's recent.json)."""
    (fs.orbitink / "recent.json").write_text(json.dumps(
        {"books": [{"path": path, "title": book.get("title", ""), "author": book.get("author", "")}
                   for path, book in books]}))


def write_stats_queue(fs: SimFs, book_hash: str, count: int) -> Path:
    """Reading sessions queued for upload, as the reader leaves them when a book closes."""
    state_dir = fs.state_dir(book_hash)
    state_dir.mkdir(parents=True, exist_ok=True)
    start = int(time.time()) - 3 * 3600
    events = b"".join(STATS_EVENT.pack(start + i * 90, 60, 1000 + i * 10, 10000, 0, 0, 0) for i in range(count))
    path = state_dir / STATS_QUEUE
    path.write_bytes(STATS_MAGIC + events)
    return path


def scenario_library_sync_sends_other_books() -> None:
    """A book read here and left for another, with no sync since: the sleep sync of the open
    book also sends its queued reading sessions and its position, because the server still
    holds what its last sync left there. The position is read back before the marker moves."""
    manifest, library = load_seed()
    other = manifest["progress"][9]
    peer = peer_device(manifest)
    peer.put_progress(other["hash"], other["progress"], other["percentage"])
    server_ts = int(peer.get_progress(other["hash"])["timestamp"])
    try:
        with sd_card(manifest) as fs:
            fs.enable_sync_on_sleep()
            open_path = fs.open_book(library[FRESH_BOOK["library_sync_open_book"]], progress=(0, 0, 10))
            other_path = place_book(fs, other)
            write_progress_bin(fs.progress_file(other_path), 4, 0, 1)
            fs.write_sync_marker(other["hash"], server_ts, (0, 0, 10))
            queue = write_stats_queue(fs, other["hash"], 3)
            write_recents(fs, [(open_path, library[FRESH_BOOK["library_sync_open_book"]]), (other_path, other)])

            output = sleep_sync(fs, timeout_s=120)
            assert "Library sync prepared: 1 books, 1 positions" in output, output[-3000:]
            assert "Uploaded 3 reading-session events" in output, "the queued sessions were not sent"
            assert not queue.exists(), "the sent sessions stayed queued"
            remote = peer.get_progress(other["hash"])
            assert remote.get("device_id") == SIM_DEVICE_ID, f"the other book's position was not sent: {remote}"
            assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"
            marker = fs.read_sync_marker(other["hash"])
            assert marker and marker["timestamp"] == int(remote["timestamp"]), \
                f"the marker does not hold the server's date: {marker} vs {remote}"
            assert marker["position"] == (4, 0, 1), f"the marker does not hold the sent position: {marker}"
    finally:
        peer.put_progress(other["hash"], other["progress"], other["percentage"])


def scenario_library_sync_leaves_book_read_elsewhere() -> None:
    """The same closed book, but another reader moved it on the server after its last sync
    here: the library sync sends nothing for it and leaves it to the book's own sync, which
    can show the choice. The other reader's position stays on the server."""
    manifest, library = load_seed()
    other = manifest["progress"][9]
    peer = peer_device(manifest)
    peer.put_progress(other["hash"], other["progress"], other["percentage"])
    server_ts = int(peer.get_progress(other["hash"])["timestamp"])
    try:
        with sd_card(manifest) as fs:
            fs.enable_sync_on_sleep()
            open_path = fs.open_book(library[FRESH_BOOK["library_sync_open_book"]], progress=(0, 0, 10))
            other_path = place_book(fs, other)
            write_progress_bin(fs.progress_file(other_path), 4, 0, 1)
            # This device's last sync of the book saw an older server position.
            fs.write_sync_marker(other["hash"], server_ts - 600, (0, 0, 10))
            write_recents(fs, [(open_path, library[FRESH_BOOK["library_sync_open_book"]]), (other_path, other)])

            output = sleep_sync(fs, timeout_s=120)
            assert "left to its own sync" in output, output[-3000:]
            remote = peer.get_progress(other["hash"])
            assert remote.get("device_id") != SIM_DEVICE_ID, f"the library sync overwrote the other reader: {remote}"
            marker = fs.read_sync_marker(other["hash"])
            assert marker and marker["timestamp"] == server_ts - 600, f"the marker moved: {marker}"
    finally:
        peer.put_progress(other["hash"], other["progress"], other["percentage"])


def scenario_library_sync_from_bookorbit_page() -> None:
    """With no book open, the BookOrbit page's Sync sends what a recent book still owes the
    server, as the sleep sync does."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["library_sync_page_book"]]
    with sd_card(manifest) as fs:
        fs.write_settings()
        sim_path = place_book(fs, book)
        write_progress_bin(fs.progress_file(sim_path), 3, 0, 1)
        queue = write_stats_queue(fs, book["hash"], 2)
        # Not a catalog download and never synced: its position is the book's own sync's to
        # send, but its queued sessions go out.
        write_recents(fs, [(sim_path, book)])
        output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=40)
        assert "Library sync prepared: 1 books, 0 positions" in output, output[-3000:]
        assert "Uploaded 2 reading-session events" in output, "the queued sessions were not sent"
        assert not queue.exists(), "the sent sessions stayed queued"
