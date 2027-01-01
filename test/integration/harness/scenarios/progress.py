"""Reading position: the Smart sync started from the home screen, and Sync on Sleep, which
syncs from behind the sleep screen and leaves to the user what it cannot settle alone."""

from __future__ import annotations

import time

from formats import read_progress_bin, write_progress_bin
from server import FRESH_BOOK, admin_book, device, load_seed, open_in_web_reader, peer_device, web_session
from sim import (LIBRARY, POWER_PRESS, SHORT_PWRBTN_BOOKORBIT_SYNC, SIM_DEVICE_ID, in_place_env, run_simulator, sd_card,
                 sleep_sync, sync)


def scenario_sync_progress_pull() -> None:
    """A further server-side position (seeded by the synthetic peer) reaches the
    simulator through a Smart sync triggered from the home screen, and lands in both
    of its local progress homes."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][0]

    with sd_card(manifest) as fs:
        # Local progress: the very beginning, clearly behind the seeded 40%.
        sim_path = fs.open_book(seeded)
        # A first sync of a book has no history, so Smart sync shows the Apply/Upload choice.
        sync(fs, "apply")

        for home, progress in (("path-keyed", read_progress_bin(fs.progress_file(sim_path))),
                               ("content-keyed",
                                read_progress_bin(fs.book_state_dir(LIBRARY / seeded["file"]) / "progress.bin"))):
            assert progress is not None, f"{home} progress.bin missing after sync"
            assert progress["spine"] > 0, f"{home} progress did not advance: {progress}"


def scenario_sync_unopened_book_pulls_remote() -> None:
    """A book started on another reader and copied to the card, never opened here (no
    cache, no progress): BookOrbit Sync (the Power key) lands on the other reader's
    position instead of failing or sending the start of the book. The KOReader
    "Sync Book" route, which must build the book before Wi-Fi, is covered by the
    upload smoke mode current-menu-cold-uncached."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][7]
    before = device(manifest, manifest["peer_device_id"]).get_progress(seeded["hash"])

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(seeded, progress=None)
        assert not fs.epub_cache_dir(sim_path).exists(), "the fixture must start without a cache"
        output = sync(fs, "apply")
        assert "Updating progress" not in output, "applying the remote position sent one back"
        progress = read_progress_bin(fs.progress_file(sim_path))
        assert progress is not None, f"no progress.bin after the sync:\n{output[-2000:]}"
        assert progress["spine"] > 0, f"the remote position was not applied: {progress}"

    after = device(manifest, manifest["peer_device_id"]).get_progress(seeded["hash"])
    assert float(after.get("percentage", 0)) == float(before.get("percentage", 0)), \
        f"the never-opened book pushed its start over the remote position: {before} -> {after}"


def scenario_sync_unopened_book_without_remote() -> None:
    """A book never opened here and unknown to the server: nothing to settle. The sync
    ends cleanly and sends no start-of-book position for a book nobody has read."""
    manifest, library = load_seed()
    book = library[FRESH_BOOK["sync_unopened_no_remote"]]

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(book, progress=None)
        output = sync(fs, "none")
    # BookOrbit serves an unknown book as 0 % with no position: equal to the never-opened
    # copy, so the sync settles as already synced (SYNC_COMPLETE = 9), not as a failure.
    assert "sync scenario finished (state=9)" in output, output[-2000:]
    assert "Updating progress" not in output, "a never-opened book sent a position"


def scenario_sync_progress_push() -> None:
    """A further local position reaches the server under the simulator's device id."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][1]

    with sd_card(manifest) as fs:
        # Local progress in the last chapter (the fixture has 5 spine items;
        # an out-of-range spine would be clamped back to 0): clearly ahead of
        # the seeded 40%.
        fs.open_book(seeded, progress=(4, 0, 1))
        sync(fs, "upload")

    remote = device(manifest, manifest["peer_device_id"]).get_progress(seeded["hash"])
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"
    assert remote.get("device_id") == SIM_DEVICE_ID, f"unexpected device id: {remote}"


def scenario_sync_last_page_sends_book_end() -> None:
    """Matcha 7632743b/f131e6f9 (beta.3 n° 21c): on the last page of a book whose last
    chapter fits on one page, a sync sent that page as the chapter's start, so BookOrbit
    and KOReader saw the finished book at about 80 %. The last page of the book is its
    end: 100 % and an XPointer at the end of the last chapter."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][2]
    peer = peer_device(manifest)
    # The peer's 40 % back, and this device synced after it: the smart rules push.
    peer.put_progress(seeded["hash"], seeded["progress"], seeded["percentage"])
    try:
        with sd_card(manifest) as fs:
            # The fixture's 5 spine items each fit on one page: spine 4, page 0 of 1 is the end.
            fs.open_book(seeded, progress=(4, 0, 1))
            fs.write_sync_marker(seeded["hash"], int(time.time()) + 3600)
            sync(fs, "upload")
        remote = peer.get_progress(seeded["hash"])
        assert remote.get("device_id") == SIM_DEVICE_ID, f"the push did not reach the server: {remote}"
        assert float(remote.get("percentage", 0)) >= 0.999, f"the book's last page was not sent as its end: {remote}"
        assert "DocFragment[5]" in remote.get("progress", ""), f"not in the last chapter: {remote}"

        # L2 RT-1: that end comes back. Another reader sends it, and this device, at the
        # start of the book, opens on the last page of the last chapter: not on its start
        # (the one-page chapter's page 0 is both) and not past its end.
        peer.put_progress(seeded["hash"], remote["progress"], 1.0)
        with sd_card(manifest) as fs:
            sim_path = fs.open_book(seeded, progress=(0, 0, 1))
            sync(fs, "apply", what="pull of the book's end")
            for home, progress in (("path-keyed", read_progress_bin(fs.progress_file(sim_path))),
                                   ("content-keyed",
                                    read_progress_bin(fs.book_state_dir(LIBRARY / seeded["file"]) / "progress.bin"))):
                assert progress is not None, f"{home} progress.bin missing after the pull"
                assert progress["spine"] == 4, f"{home}: the end did not land in the last chapter: {progress}"
                count = progress.get("pageCount", 0)
                assert count >= 1 and progress["page"] == count - 1, \
                    f"{home}: the end did not land on the last page: {progress}"
    finally:
        peer.put_progress(seeded["hash"], seeded["progress"], seeded["percentage"])


def scenario_sleep_sync_push() -> None:
    """With Sync on Sleep on, putting the device to sleep uploads the local position
    from behind the sleep screen: sleep hands over to the sleep sync's network boot,
    which joins the saved network on its own and follows the smart rules. Its sync
    marker is the 12-byte one earlier releases wrote, so those are proven to still read."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][2]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    # Put the peer's 40% back, so every run has a position of its own to push.
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        fs.open_book(seeded, progress=(4, 0, 1))
        # This device last synced after the peer's upload, so only the local side has
        # moved since: the smart rules upload instead of leaving it to a manual sync.
        fs.write_sync_marker(book_hash, int(time.time()) + 3600)

        output = sleep_sync(fs)
        assert "Restarting into the BookOrbit sleep sync" in output, "sleep did not hand over to the sleep sync"
        assert "sync scenario finished" in output, "sleep sync never reached its end marker"

    remote = peer.get_progress(book_hash)
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"
    assert remote.get("device_id") == SIM_DEVICE_ID, f"unexpected device id: {remote}"


def scenario_sleep_sync_after_web_open() -> None:
    """Opening a book in BookOrbit's web reader between two device syncs must not hold
    back the next sleep sync (issue #91). The web reader saves the position it opens
    at, so the server's date moves while its position does not: the device's further
    position is uploaded instead of being left for a manual sync. Two runs on one
    card, so the second sync decides on the history the first one wrote."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][4]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    # The peer's 40% is the newest thing on the server again, whatever earlier runs left.
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    with sd_card(manifest) as fs:
        # 1. A manual sync from chapter 4: a first sync has no history, so the choice
        # screen comes up and the device's position is uploaded.
        sim_path = fs.open_book(seeded, progress=(3, 0, 1))
        sync(fs, "upload", what="first sync")
        marker = fs.read_sync_marker(book_hash)
        assert marker and marker["position"] == (3, 0, 1), \
            f"the upload did not record the synced position: {marker}"

        # 2. The web reader opens the book where the device left it and saves the
        # start of its own page, here the start of that chapter. Guard on the fixture
        # itself: the server must now serve that save, dated after the device's sync.
        served: dict = {}
        for _ in range(10):
            open_in_web_reader(manifest, seeded, "/body/DocFragment[4]/body/p[1]/text().0", 45)
            served = peer.get_progress(book_hash)
            if int(served.get("timestamp", 0)) > marker["timestamp"]:
                break
            time.sleep(1)
        assert served.get("device_id") == "bookorbit-web", f"the web reader's save is not served: {served}"
        assert int(served["timestamp"]) > marker["timestamp"], \
            f"the web reader's save is not dated after the device's sync: {served} vs {marker}"

        # 3. Read on to the last chapter, then put the device to sleep.
        write_progress_bin(fs.progress_file(sim_path), 4, 0, 1)
        fs.enable_sync_on_sleep()
        fs.set_open_book(sim_path)
        output = sleep_sync(fs)
        assert "progress left for the next manual sync" not in output, \
            "a web reader that only opened the book held back the device's progress"

    remote = peer.get_progress(book_hash)
    assert remote.get("device_id") == SIM_DEVICE_ID, f"the device's position was not uploaded: {remote}"
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced: {remote}"


def scenario_sleep_sync_conflict() -> None:
    """Another reader really read further since this device's last sync, and so did
    this device: nobody is there to arbitrate, so the sleep sync leaves both positions
    and its own history alone. The guard on sleep_sync_after_web_open, which must not
    turn into "the device always wins"."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][5]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    now = int(time.time())
    # The peer is in chapter 4 since a moment ago.
    peer.put_progress(book_hash, "/body/DocFragment[4]/body/p[1]/text().0", 0.70, timestamp=now)

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        # This device last synced an hour ago in chapter 3, and has reached chapter 5.
        fs.open_book(seeded, progress=(4, 0, 1))
        fs.write_sync_marker(book_hash, now - 3600, position=(2, 0, 1))

        output = sleep_sync(fs)
        assert "Sleep sync: progress left for the next manual sync" in output, \
            "the sleep sync settled a conflict on its own"
        marker = fs.read_sync_marker(book_hash)
        assert marker and marker["position"] == (2, 0, 1), f"an unsettled sync rewrote its history: {marker}"

    remote = peer.get_progress(book_hash)
    assert remote.get("device_id") == manifest["peer_device_id"], \
        f"the other reader's position was overwritten: {remote}"


def scenario_sleep_sync_keeps_progress_reset() -> None:
    """The book's progress was reset in BookOrbit since this device's last sync. The
    server serves that as the start of the book, dated now and under the web reader's
    id, and holds back what a device uploads over it until that device has been to the
    start. The sleep sync must not take it for a web reader that only opened the book:
    the device is further on, and its position stays where it is, unsent; the reset is
    still served afterwards."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][6]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    last_sync = int(time.time()) - 3600

    try:
        admin, file_id = web_session(manifest, seeded)
        admin.reset_progress(file_id)
        served = peer.get_progress(book_hash)
        assert served.get("device_id") == "bookorbit-web" and float(served.get("percentage", 1)) == 0, \
            f"the server does not serve the reset: {served}"

        with sd_card(manifest) as fs:
            fs.enable_sync_on_sleep()
            # This device last synced an hour ago in chapter 4, and has reached chapter 5.
            fs.open_book(seeded, progress=(4, 0, 1))
            fs.write_sync_marker(book_hash, last_sync, position=(3, 0, 1))

            output = sleep_sync(fs)
            assert "Sleep sync: progress left for the next manual sync" in output, \
                "the sleep sync did not leave a progress reset to the user"
            # An upload would have rewritten the device's history.
            marker = fs.read_sync_marker(book_hash)
            assert marker == {"timestamp": last_sync, "position": (3, 0, 1)}, \
                f"the sleep sync settled a progress reset on its own: {marker}"

        served = peer.get_progress(book_hash)
        assert served.get("device_id") == "bookorbit-web" and float(served.get("percentage", 1)) == 0, \
            f"the reset is no longer served: {served}"
    finally:
        # Lift the reset for the next run: the server drops it once a device has pushed
        # the start position and then another one.
        peer.put_progress(book_hash, "/body/DocFragment[1]/body", 0.0)
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_progress_reset_converges() -> None:
    """The book's progress was reset in BookOrbit. A manual sync that applies the reset
    tells the server this device is back at the start, so what it uploads afterwards is
    shared again instead of held back behind the reset (the server keeps every upload of a
    device to itself until that device has pushed the start of the book)."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][6]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)

    try:
        admin, file_id = web_session(manifest, seeded)
        admin.reset_progress(file_id)
        served = peer.get_progress(book_hash)
        assert served.get("device_id") == "bookorbit-web" and float(served.get("percentage", 1)) == 0, \
            f"the server does not serve the reset: {served}"

        with sd_card(manifest) as fs:
            # Further on than the reset, with no sync history: the choice screen, answered Apply.
            fs.open_book(seeded, progress=(4, 0, 1))
            output = sync(fs, "apply")
            assert "Progress reset: start of the book confirmed to the server" in output, \
                "applying the reset did not push the start of the book"
            progress = read_progress_bin(fs.book_state_dir(LIBRARY / seeded["file"]) / "progress.bin")
            assert progress is not None and progress["spine"] == 0, f"the reset was not applied: {progress}"

            # Read on, then upload: the server shares it, the reset is done.
            fs.open_book(seeded, progress=(3, 0, 1))
            sync(fs, "upload")

        remote = peer.get_progress(book_hash)
        assert remote.get("device_id") == SIM_DEVICE_ID and float(remote.get("percentage", 0)) > 0.5, \
            f"the upload after the reset was held back: {remote}"
    finally:
        peer.put_progress(book_hash, "/body/DocFragment[1]/body", 0.0)
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_upload_over_reset_is_kept() -> None:
    """The book's progress was reset in BookOrbit, and on the choice screen the reader keeps
    this device's position instead. The server answers 200 to every upload but holds back a
    device's positions until that device has taken the reset, so the upload first takes it
    (the start of the book), then sends the position, and reads it back: the server shares
    it, and the sync marker carries the server's date."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][6]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)

    try:
        admin, file_id = web_session(manifest, seeded)
        admin.reset_progress(file_id)
        served = peer.get_progress(book_hash)
        assert served.get("device_id") == "bookorbit-web" and float(served.get("percentage", 1)) == 0, \
            f"the server does not serve the reset: {served}"

        with sd_card(manifest) as fs:
            fs.open_book(seeded, progress=(4, 0, 1))
            output = sync(fs, "upload")
            assert "Progress reset: start of the book confirmed to the server" in output, \
                "keeping the device position did not take the reset first"
            assert "Upload kept by the server" in output, output[-2000:]
            marker = fs.read_sync_marker(book_hash)
            assert marker is not None and marker["position"] == (4, 0, 1), f"no sync marker: {marker}"

        remote = peer.get_progress(book_hash)
        assert remote.get("device_id") == SIM_DEVICE_ID and float(remote.get("percentage", 0)) > 0.5, \
            f"the kept position was held back behind the reset: {remote}"
        assert marker["timestamp"] == int(remote.get("timestamp", 0)), \
            f"the marker does not carry the server's date: {marker} vs {remote}"
    finally:
        peer.put_progress(book_hash, "/body/DocFragment[1]/body", 0.0)
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_after_reading_reset() -> None:
    """Reset reading (book details, "…") on a book the server holds further on: the next
    sync sends this device's start of the book instead of offering the old position back.
    Without the reset record, the same card (local at the start, server where this device
    last synced it) is a conflict, and the "apply" answer below would bring it back."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][4]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    try:
        with sd_card(manifest) as fs:
            # What the reset leaves: no position (the reader reopened the book at its start),
            # the history of the last sync, made where the server still is, and the record.
            fs.open_book(seeded, progress=(0, 0, 1))
            fs.write_sync_marker(book_hash, int(time.time()) + 3600, position=(2, 0, 1))
            fs.write_reading_reset(book_hash, int(time.time()) + 60)
            output = sync(fs, "apply")
            assert "Progress decision: upload local (reading reset on this device)" in output, output[-2000:]
            assert not fs.reading_reset_pending(book_hash), "the reset record outlived the upload"

        remote = peer.get_progress(book_hash)
        assert remote.get("device_id") == SIM_DEVICE_ID, f"the start of the book was not sent: {remote}"
        assert float(remote.get("percentage", 1)) < 0.1, f"the server kept the old position: {remote}"
    finally:
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_reading_reset_then_read_elsewhere() -> None:
    """Reset reading, then the book read further on another reader before this device syncs:
    that position is not the one thrown away. The usual rules apply it, and the record goes."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][4]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    try:
        with sd_card(manifest) as fs:
            sim_path = fs.open_book(seeded, progress=(0, 0, 1))
            # The last sync and the reset both predate the other reader's position.
            fs.write_sync_marker(book_hash, int(time.time()) - 7200, position=(0, 0, 1))
            fs.write_reading_reset(book_hash, int(time.time()) - 3600)
            output = sync(fs, "upload")
            assert "Reading reset predates a newer server position" in output, output[-2000:]
            assert "Progress decision: apply server" in output, output[-2000:]
            assert not fs.reading_reset_pending(book_hash), "the reset record outlived the sync"
            progress = read_progress_bin(fs.progress_file(sim_path))
            assert progress is not None and progress["spine"] > 0, f"the other reader's position was lost: {progress}"

        remote = peer.get_progress(book_hash)
        assert remote.get("device_id") == manifest["peer_device_id"], f"the reset overwrote newer reading: {remote}"
    finally:
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_after_read_again_starts_a_reread() -> None:
    """"Read again" on a finished book (maintainer 19/12): BookOrbit keeps each read of a book as its
    own reading attempt. Once the device sends the start of the book over the finished position,
    the server opens a new read beside the finished one instead of rewriting it, so the sessions
    read from then on belong to the second read."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][5]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    admin, book_id = admin_book(manifest, seeded)
    before = {attempt["id"] for attempt in admin.reading_attempts(book_id)}

    try:
        # Finished on another reader: the server closes a completed read.
        peer.put_progress(book_hash, "/body/DocFragment[5]/body", 1.0)
        attempts = admin.reading_attempts(book_id)
        assert any(a["outcome"] == "completed" for a in attempts), f"the finish made no completed read: {attempts}"

        with sd_card(manifest) as fs:
            # What "Read again" leaves: the book at its start, the history of a sync at the end.
            fs.open_book(seeded, progress=(0, 0, 1))
            fs.write_sync_marker(book_hash, int(time.time()) + 3600, position=(4, 0, 1))
            fs.write_reading_reset(book_hash, int(time.time()) + 60)
            output = sync(fs, "apply")
            assert "Progress decision: upload local (reading reset on this device)" in output, output[-2000:]

        attempts = admin.reading_attempts(book_id)
        completed = [a for a in attempts if a["outcome"] == "completed"]
        current = [a for a in attempts if a["outcome"] is None]
        assert completed, f"the finished read was rewritten: {attempts}"
        assert len(current) == 1, f"no second read opened on the server: {attempts}"
    finally:
        for attempt in admin.reading_attempts(book_id):
            if attempt["id"] not in before:
                admin.delete_reading_attempt(book_id, attempt["id"])
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_sleep_sync_cancel() -> None:
    """A Power press during the sleep sync cancels it and wakes the device the way a
    power-button wake would."""
    manifest, _ = load_seed()

    with sd_card(manifest) as fs:
        fs.enable_sync_on_sleep()
        fs.open_book(manifest["progress"][3], progress=None)
        # The 2500 ms press puts the device to sleep, which restarts it into the sleep
        # sync; the press of the second script lands inside that boot, while the sync
        # joins Wi-Fi. The simulator samples the button only when the sync checks for a
        # wake, first as the join ends, and the 20 ms hold completes at a later check, so
        # the press must be down before the sync's requests start: BookOrbit 3.7.0 answers
        # them all within the few hundred milliseconds an earlier press would leave.
        # Woken, the device stays on its home screen, so the run only ends at the timeout.
        output = run_simulator(fs, input_script="2500:POWER:120", choice="none",
                               timeout_s=14, after_reboot_script="100:POWER:600")
        assert "Restarting into the BookOrbit sleep sync" in output, "sleep did not hand over to the sleep sync"
        assert "Sleep sync cancelled: the device was woken" in output, "the press did not cancel the sleep sync"
        cancelled_at = output.index("Sleep sync cancelled")
        assert "Wake route: PowerButton" in output[cancelled_at:], "the cancel did not boot as a power-button wake"
        assert "Sleep sync over" not in output, "a sleep sync ran to its end despite the press"


def scenario_sync_progress_logged_for_portal() -> None:
    """A BookOrbit sync leaves its requests in the sync log, which the portal's Overview
    (BookOrbit tile, Recent activity) and the device's Sync History read. Before, only the
    KOReader client and the statistics wrote it, and the portal said "Never synced" after
    BookOrbit syncs."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][3]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    # The peer's 40% back, and this device synced after it: the smart rules push.
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    with sd_card(manifest) as fs:
        fs.open_book(seeded, progress=(4, 0, 1))
        fs.write_sync_marker(book_hash, int(time.time()) + 3600)
        sync(fs, "upload")
        log = fs.path("/.orbitink/sync.log")
        assert log.is_file(), "the BookOrbit sync wrote no sync log"
        lines = log.read_text().splitlines()
        assert any(" GET /syncs/progress/:document " in line for line in lines), f"no progress read logged: {lines}"
        pushes = [line for line in lines if " PUT /syncs/progress " in line]
        assert pushes and pushes[-1].endswith("result=ok"), f"the progress push was not logged as sent: {lines}"
        assert " http=200 " in pushes[-1], f"the progress push was logged without the server's status: {pushes[-1]}"
        assert all(book_hash not in line for line in lines), "the log names the book"

    remote = peer.get_progress(book_hash)
    assert remote.get("device_id") == SIM_DEVICE_ID, f"the push did not reach the server: {remote}"


def scenario_progress_put_ignores_client_clock() -> None:
    """Clock n° 20: at boot the clock chip pulls back a system clock that drifted up to a
    day ahead, so a device can upload a position dated 35 min ahead, then a further one
    dated earlier. The server must not arbitrate a device's own uploads by the timestamp
    it sends: the last upload is the position served, whatever its date, and the date
    served is the server's own."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][7]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    now = int(time.time())
    try:
        peer.put_progress(book_hash, "/body/DocFragment[3]/body/p[1]/text().0", 0.30, timestamp=now + 2100)
        peer.put_progress(book_hash, "/body/DocFragment[5]/body/p[1]/text().0", 0.50, timestamp=now + 300)
        served = peer.get_progress(book_hash)
        assert float(served.get("percentage", 0)) == 0.50, f"the further page dated earlier lost: {served}"
        assert int(served.get("timestamp", 0)) < now + 300, f"the server served the device's date: {served}"
    finally:
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])


def scenario_progress_after_reader_rename() -> None:
    """Beta.3 n° 29 renames readers that still send the old default name ("Crossink EEGO
    A4" becomes "OrbitInk EEGO A4"); the device id stays. A book synced under the old name
    must never get that position back once the reader syncs under the new one: not on
    the reader, not on KOReader, not in BookOrbit's web reader or iOS app (L1 NAME-1).
    The old position is further on, so serving it by mistake would show."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][5]
    book_hash = seeded["hash"]
    stamp = int(time.time())
    reader = device(manifest, f"crossink-rename-{stamp}", auth=True)
    koreader = device(manifest, f"koreader-rename-{stamp}", auth=True)
    koreader.device_model = "KOReader"
    admin, file_id = web_session(manifest, seeded)

    def served(percentage: float, name: str) -> None:
        for client in (reader, koreader):
            got = client.get_progress(book_hash)
            assert float(got.get("percentage", 0)) == percentage and got.get("device") == name, \
                f"{client.device_model} was served {got}, expected {percentage} from {name}"
        web = admin.web_progress(file_id)
        assert abs(float(web.get("percentage", 0)) - percentage * 100) < 0.01, \
            f"the web reader and iOS app open at {web.get('percentage')}%, expected {percentage * 100}%"

    try:
        reader.device_model = "Crossink EEGO A4"
        reader.put_progress(book_hash, "/body/DocFragment[9]/body/p[1]/text().0", 0.60)
        served(0.60, "Crossink EEGO A4")
        time.sleep(1.1)  # the server dates positions to the second
        reader.device_model = "OrbitInk EEGO A4"
        reader.put_progress(book_hash, "/body/DocFragment[3]/body/p[1]/text().0", 0.20)
        served(0.20, "OrbitInk EEGO A4")
        time.sleep(1.1)
        koreader.put_progress(book_hash, "/body/DocFragment[4]/body/p[1]/text().0", 0.30)
        served(0.30, "KOReader")
        time.sleep(1.1)
        reader.put_progress(book_hash, "/body/DocFragment[5]/body/p[1]/text().0", 0.35)
        served(0.35, "OrbitInk EEGO A4")
    finally:
        device(manifest, manifest["peer_device_id"], auth=True).put_progress(
            book_hash, seeded["progress"], seeded["percentage"])


def scenario_sync_after_data_folder_migration() -> None:
    """Beta.3 n° 1, lot D: a card left by beta.2 (data in /.crosspoint, sync journal and
    server note in /.crossink) boots into the single /.orbitink folder, and the first
    BookOrbit sync after it still knows the account, the open book's position and the
    journal of earlier syncs: the position reaches the server, the old journal lines stay
    ahead of the new ones and the server note is rewritten in the data folder."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][8]

    with sd_card(manifest) as fs:
        # Last chapter (5 spine items, as in scenario_sync_progress_push): clearly ahead of
        # the seeded 40 %.
        sim_path = fs.open_book(seeded, progress=(4, 0, 1))
        old_data = fs.fs / ".crosspoint"
        fs.orbitink.rename(old_data)
        old_extra = fs.fs / ".crossink"
        old_extra.mkdir()
        (old_extra / "sync.log").write_text("beta.2 sync line\n")
        (old_extra / "server.txt").write_text("beta.2 server note\n")

        output = sync(fs, "upload")
        assert "Data folder: migrated" in output, "the boot did not migrate the beta.2 layout"
        for gone in (old_data, old_extra):
            assert not gone.exists(), f"{gone.name} is still on the card after the migration"
        progress = read_progress_bin(fs.progress_file(sim_path))
        assert progress is not None and progress["spine"] == 4, f"the moved position was not kept: {progress}"
        log = fs.path("/.orbitink/sync.log").read_text(errors="replace")
        assert log.startswith("beta.2 sync line\n"), "the moved sync journal lost its earlier lines"
        assert len(log.splitlines()) > 1, "this sync wrote nothing after the moved lines"
        # The sync rewrites the server note in place, where the moved one now lives.
        assert fs.path("/.orbitink/server.txt").is_file(), "no server note in the data folder"

    remote = device(manifest, manifest["peer_device_id"]).get_progress(seeded["hash"])
    assert float(remote.get("percentage", 0)) > 0.5, f"server progress not advanced after the migration: {remote}"
    assert remote.get("device_id") == SIM_DEVICE_ID, f"unexpected device id: {remote}"


def scenario_open_check_pulls_before_reading() -> None:
    """Sync When Opening a Book: Read on the book's sheet (Library) starts the BookOrbit sync
    before the reader, through its network boot then in place, joins the saved network without
    the Wi-Fi list, and applies the position read elsewhere with no choice screen (only the
    server moved since this device's last sync). The run ends where the reader would open."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][0]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])

    for env in (None, in_place_env()):
        with sd_card(manifest) as fs:
            fs.update_bookorbit(checkOnOpen=True)
            sim_path = fs.open_book(seeded, progress=(0, 0, 10))
            fs.write_sync_marker(book_hash, int(time.time()) - 3600, (0, 0, 10))
            # Home -> Library, its only book's sheet, then Read.
            output = run_simulator(fs, "6000:CONFIRM;8000:CONFIRM;10000:CONFIRM", choice="none", timeout_s=90,
                                   extra_env=env)
            assert "Checking BookOrbit before opening" in output, f"the open check never started:\n{output[-2000:]}"
            assert ("Silent restart" in output) == (env is None), f"restart expected: {env is None}"
            assert "sync scenario finished" in output, f"the open check never settled:\n{output[-2000:]}"
            assert "Updating progress" not in output, "the open check sent the start of the book back"
            progress = read_progress_bin(fs.progress_file(sim_path))
            assert progress is not None and progress["spine"] > 0, f"the remote position was not applied: {progress}"


def scenario_sync_in_place() -> None:
    """EEGO A4 with enough memory: a sync from the open book takes the position read
    elsewhere and comes back to the book with no restart, twice in a row, and the second
    one finds both sides level."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][0]
    peer_device(manifest).put_progress(seeded["hash"], seeded["progress"], seeded["percentage"])

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(seeded)
        fs.set_asleep_in_book(sim_path)
        output = run_simulator(fs, f"{POWER_PRESS};20000:POWER:120;34000:QUIT", choice="apply", timeout_s=60,
                               wake_into_reader=True, extra_env=in_place_env(), quit_after_sync=False)
        assert "Silent restart" not in output, f"the sync restarted:\n{output[-3000:]}"
        assert output.count("Progress fetch result=0") == 2, f"expected two syncs:\n{output[-3000:]}"
        assert output.count("Network screen closes in place") == 2, output[-3000:]
        after = output.rsplit("Network screen closes in place", 1)[1]
        assert "Entering activity: EpubReader" in after, f"the book did not come back:\n{after[-2000:]}"
        assert "Updating progress" not in output, "applying the remote position sent one back"
        progress = read_progress_bin(fs.progress_file(sim_path))
        assert progress is not None and progress["spine"] > 0, f"the remote position was not applied: {progress}"


def scenario_sync_in_place_short_memory() -> None:
    """A sync in place restarts when memory runs short: before the first request, and it
    then ends from its network boot; or once over, on the way back to the book."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][0]
    peer_device(manifest).put_progress(seeded["hash"], seeded["progress"], seeded["percentage"])

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(seeded)
        output = run_simulator(fs, POWER_PRESS, choice="apply", timeout_s=90,
                               extra_env=in_place_env(free=104_000))
        assert "Not enough memory to sync in place: restarting" in output, output[-3000:]
        assert output.count("Silent restart to RestartSync") == 1, f"expected one restart:\n{output[-3000:]}"

    with sd_card(manifest) as fs:
        sim_path = fs.open_book(seeded)
        output = run_simulator(fs, POWER_PRESS, choice="apply", timeout_s=90, after_reboot_script="6000:QUIT",
                               extra_env=in_place_env(free=90_000, opens_from=80_000, wifi=20_000), quit_after_sync=False)
        assert "Network screen closes with a restart" in output, output[-3000:]
        assert "Silent restart to RestartReader" in output, output[-3000:]
        assert "Silent restart to RestartSync" not in output, "the sync did not run in place"
        progress = read_progress_bin(fs.progress_file(sim_path))
        assert progress is not None and progress["spine"] > 0, f"the remote position was not applied: {progress}"


SHORT_PWRBTN_MARK_FINISHED = 9  # CrossPointSettings::SHORT_PWRBTN::MARK_FINISHED


def scenario_marked_finished_sends_the_end() -> None:
    """A book marked finished counts as 100 % (maintainer, 22/12). The end-of-book prompt
    comes at 99 % of the book, and accepting it left the reader, Home, the Library and
    BookOrbit at the page it came on. Marking a book finished in the reader (here from a
    shortcut, mid-book) moves it to its last page, and the next sync sends the book's end."""
    manifest, _ = load_seed()
    seeded = manifest["progress"][2]
    book_hash = seeded["hash"]
    peer = peer_device(manifest)
    peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])
    try:
        with sd_card(manifest) as fs:
            sim_path = fs.open_book(seeded, progress=(1, 0, 1))
            fs.set_asleep_in_book(sim_path)
            fs.write_settings(shortPwrBtn=SHORT_PWRBTN_MARK_FINISHED)
            # This device synced after the peer: only its own side moves, so the sync uploads.
            fs.write_sync_marker(book_hash, int(time.time()) + 3600, position=(1, 0, 1))
            output = run_simulator(fs, "5000:POWER:120;8000:BACK;11000:QUIT", choice="none", timeout_s=40,
                                   wake_into_reader=True)
            assert "Marked finished: moving to the end of the book" in output, output[-2000:]
            progress = read_progress_bin(fs.progress_file(sim_path))
            assert progress is not None and progress["spine"] == 4, f"the book did not move to its end: {progress}"

            fs.update_settings(shortPwrBtn=SHORT_PWRBTN_BOOKORBIT_SYNC)
            fs.set_open_book(sim_path)
            sync(fs, "upload")

        remote = peer.get_progress(book_hash)
        assert remote.get("device_id") == SIM_DEVICE_ID, f"the end of the book was not sent: {remote}"
        assert float(remote.get("percentage", 0)) >= 0.999, f"the server does not hold the book's end: {remote}"
    finally:
        peer.put_progress(book_hash, seeded["progress"], seeded["percentage"])
