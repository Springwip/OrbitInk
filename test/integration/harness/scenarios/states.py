"""Book status and rating, settled with BookOrbit both ways by the library sync
(BookOrbitStatusSync): a book read in BookOrbit is finished here, a book abandoned or rated
here is so in BookOrbit."""

from __future__ import annotations

import time
from pathlib import Path

from formats import read_book_states, read_progress_bin, write_book_states, write_progress_bin
from kosync import BASE_URL, request_json
from server import FRESH_BOOK, admin_book, load_seed, peer_device
from sim import HOME_TILE_SYNC, LIBRARY, SIM_DEVICE_ID, SimFs, run_simulator, sd_card

STATES_FILE = "bookorbit_states.bin"
READING, COMPLETE, ABANDONED = 0, 1, 2
SHORT_PWRBTN_MARK_FINISHED = 9  # CrossPointSettings::SHORT_PWRBTN::MARK_FINISHED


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


def scenario_states_finished_from_sheet_sends_the_end() -> None:
    """A book finished here from its sheet, without opening it, counts as 100 % in BookOrbit
    too (maintainer, 22/12): the BookOrbit page's Sync sends its status and the end of the
    book, over a position another reader sent before the finish. The book keeps its saved
    page here, and the next pass has nothing more to send."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["states_finished_from_sheet"]]
    _, book_id = admin_book(manifest, book)
    peer = peer_device(manifest)
    peer.set_read_status(book_id, "reading")
    peer.put_progress(book["hash"], "/body/DocFragment[2]/body/p[1]", 0.4)
    try:
        with sd_card(manifest) as fs:
            sim_path = place_bookorbit_book(fs, book, book_id)
            # The finished mark as the sheet leaves it: the reader writes the statistics file
            # (here from a shortcut), then the saved page and the states record are put back
            # to a book read up to chapter 2 and finished after the other reader's position.
            fs.set_asleep_in_book(sim_path)
            write_progress_bin(fs.progress_file(sim_path), 1, 0, 1)
            fs.write_settings(shortPwrBtn=SHORT_PWRBTN_MARK_FINISHED)
            output = run_simulator(fs, "5000:POWER:120;8000:BACK;11000:QUIT", choice="none", timeout_s=40,
                                   wake_into_reader=True)
            assert "Marked finished" in output, output[-2000:]
            write_progress_bin(fs.progress_file(sim_path), 1, 0, 1)
            fs.set_open_book("")
            write_book_states(fs.orbitink / STATES_FILE, BASE_URL, [{
                "book_id": book_id, "agreed": (READING, 0), "status_at": int(time.time()) + 60}])
            fs.update_settings(shortPwrBtn=1)

            output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=90)
            assert f"{sim_path} finished here, its end goes to BookOrbit" in output, output[-3000:]
            assert "Book states: 1 books, 0 applied here, 1 sent" in output, output[-3000:]
            remote = peer.get_progress(book["hash"])
            assert remote.get("device_id") == SIM_DEVICE_ID, f"the end of the book was not sent: {remote}"
            assert float(remote.get("percentage", 0)) >= 0.999, f"BookOrbit does not hold the book's end: {remote}"
            status, _ = server_state(peer, book_id)
            assert status == "read", f"BookOrbit did not get the finished mark: {status}"
            progress = read_progress_bin(fs.progress_file(sim_path))
            assert progress is not None and progress["spine"] == 1, f"the saved page moved: {progress}"

            output = run_simulator(fs, input_script=HOME_TILE_SYNC, choice="none", timeout_s=90)
            assert "finished here, its end goes" not in output, "the end was sent again"
            assert "Book states: 1 books, 0 applied here, 0 sent" in output, output[-3000:]
    finally:
        peer.set_read_status(book_id, "unread")
