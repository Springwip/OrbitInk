"""Book status and rating, settled with BookOrbit both ways by the library sync
(BookOrbitStatusSync): a book read in BookOrbit is finished here, a book abandoned or rated
here is so in BookOrbit."""

from __future__ import annotations

import time
from pathlib import Path

from formats import read_book_states, write_book_states
from kosync import BASE_URL, request_json
from server import FRESH_BOOK, admin_book, load_seed, peer_device
from sim import HOME_TILE_SYNC, LIBRARY, SimFs, run_simulator, sd_card

STATES_FILE = "bookorbit_states.bin"
READING, COMPLETE, ABANDONED = 0, 1, 2


def place_bookorbit_book(fs: SimFs, book: dict, book_id: int) -> str:
    """A BookOrbit book on the card, recorded in the download index as a catalog download is."""
    sim_path = f"/books/{Path(book['file']).name}"
    dest = fs.place(LIBRARY / book["file"], sim_path)
    fs.write_download_index([(book_id, sim_path, dest.stat().st_size)], version=2)
    return sim_path


def set_rating(dev, book_id: int, rating: int | None) -> None:
    request_json("PUT", dev.api(f"/plugin/catalog/books/{book_id}/rating"), dev._headers(), {"rating": rating},
                 ok=(200,))


def server_state(dev, book_id: int) -> tuple[str | None, float | None]:
    detail = dev.catalog_book_detail(book_id)
    book = detail.get("book", detail)
    return book.get("readStatus"), book.get("rating")


def scenario_states_read_in_bookorbit_finishes_here() -> None:
    """The maintainer's case: a book marked read in BookOrbit is marked finished on the reader
    by the BookOrbit page's Sync, and the agreement is recorded for the next pass."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["states_read_book"]]
    _, book_id = admin_book(manifest, book)
    peer = peer_device(manifest)
    peer.set_read_status(book_id, "read")
    try:
        with sd_card(manifest) as fs:
            fs.write_settings()
            sim_path = place_bookorbit_book(fs, book, book_id)
            output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=60)
            assert "Book states prepared: 1 books, 1 hashed" in output, output[-3000:]
            assert f"BookOrbit marks {sim_path} finished" in output, output[-3000:]
            record = read_book_states(fs.orbitink / STATES_FILE, BASE_URL)[book_id]
            assert record["agreed"] == (COMPLETE, 0), f"the agreement was not recorded: {record}"
            assert record["hash"] == book["hash"], f"the hash kept is not the book's: {record}"

            # The next pass has nothing to do: the hash is kept and both sides agree.
            output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=60)
            assert "Book states prepared: 1 books, 0 hashed" in output, output[-3000:]
            assert "Book states: 1 books, 0 applied here, 0 sent" in output, output[-3000:]
    finally:
        peer.set_read_status(book_id, "unread")


def scenario_states_abandoned_and_rated_here_reach_bookorbit() -> None:
    """A book abandoned and rated on the reader since its last sync: the sync sends both,
    because BookOrbit did not move since."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["states_pushed_book"]]
    _, book_id = admin_book(manifest, book)
    peer = peer_device(manifest)
    peer.set_read_status(book_id, "reading")
    set_rating(peer, book_id, None)
    now = int(time.time())
    try:
        with sd_card(manifest) as fs:
            fs.write_settings()
            place_bookorbit_book(fs, book, book_id)
            write_book_states(fs.orbitink / STATES_FILE, BASE_URL, [{
                "book_id": book_id, "agreed": (READING, 0), "abandoned": True, "status_at": now - 60,
                "rating": 4, "rating_at": now - 60,
            }])
            output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=60)
            assert "Book states: 1 books, 0 applied here, 1 sent" in output, output[-3000:]
            status, rating = server_state(peer, book_id)
            assert status == "abandoned", f"BookOrbit did not get the abandoned mark: {status}"
            assert rating == 4, f"BookOrbit did not get the rating: {rating}"
            record = read_book_states(fs.orbitink / STATES_FILE, BASE_URL)[book_id]
            assert record["agreed"] == (ABANDONED, 4), f"the agreement was not recorded: {record}"
    finally:
        peer.set_read_status(book_id, "unread")
        set_rating(peer, book_id, None)
