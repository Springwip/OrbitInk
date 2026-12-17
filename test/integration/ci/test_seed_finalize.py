#!/usr/bin/env python3
"""The seed's dock finalize retry (SEED-f) and its audiobook twin check (SEED-2).

finalize_once() only runs its retry when the BookOrbit server drops the finalize
connection, which a healthy CI server rarely does, so the retry is driven here by a
fake admin client: a dropped request is retried only after the server answers again
and only while files are still pending, at most three attempts in all, and a server
that stays down fails the seed. seed_non_epub_books() must refuse an audiobook upload
that the server filed into another book instead of keeping it apart.
"""

from __future__ import annotations

import contextlib
import io
import sys
from pathlib import Path

SEED = Path(__file__).resolve().parents[1] / "seed"
sys.path.insert(0, str(SEED))

import seed  # noqa: E402


class FakeAdmin:
    """Answers finalize, health and pending-count calls from scripted outcomes."""

    def __init__(self, finalize: list[object], pending: list[int], healthy: bool = True):
        self.finalize = list(finalize)  # None = success, an exception = dropped connection
        self.pending = list(pending)
        self.healthy = healthy
        self.calls: list[str] = []

    def dock_finalize_all(self, library_id: int, folder_id: int) -> None:
        self.calls.append("finalize")
        outcome = self.finalize.pop(0)
        if outcome is not None:
            raise outcome

    def wait_healthy(self, timeout_s: float) -> None:
        self.calls.append("health")
        if not self.healthy:
            raise RuntimeError("down")

    def dock_pending_count(self) -> int:
        self.calls.append("pending")
        return self.pending.pop(0)


def run(admin: FakeAdmin) -> bool:
    with contextlib.redirect_stderr(io.StringIO()):
        return seed.finalize_once(admin, 1, 1)


def check_finalize_once() -> None:
    admin = FakeAdmin([None], [])
    assert run(admin) and admin.calls == ["finalize"], admin.calls

    # Dropped, server back, files still pending: finalize again.
    admin = FakeAdmin([ConnectionResetError(), None], [3])
    assert run(admin), admin.calls
    assert admin.calls == ["finalize", "health", "pending", "finalize"], admin.calls

    # Dropped, but the server did file everything: never replayed.
    admin = FakeAdmin([ConnectionResetError()], [0])
    assert run(admin) and admin.calls == ["finalize", "health", "pending"], admin.calls

    # The server stays down: the seed fails with that cause.
    admin = FakeAdmin([ConnectionResetError()], [], healthy=False)
    assert not run(admin) and admin.calls == ["finalize", "health"], admin.calls

    # Three dropped attempts: give up, no fourth request.
    admin = FakeAdmin([OSError(), OSError(), OSError()], [2, 2, 2])
    assert not run(admin), admin.calls
    assert admin.calls.count("finalize") == 3, admin.calls

    # Anything else than a lost connection is not swallowed.
    admin = FakeAdmin([RuntimeError("HTTP 500")], [])
    try:
        run(admin)
    except RuntimeError:
        pass
    else:
        raise AssertionError("a server error was retried as a lost connection")


class FakeTwinServer:
    """Admin + peer for seed_non_epub_books(): the upload lands in `formats`."""

    def __init__(self, formats: list[str]):
        self.formats = formats
        self.uploaded: list[tuple[str, str]] = []

    def catalog_page(self, **_query) -> dict:
        return {"items": []}

    def upload_book(self, library_id: int, path: Path) -> int:
        data = path.read_bytes()
        start = data.index(b"TIT2")
        size = int.from_bytes(data[start + 4:start + 8], "big")
        self.uploaded.append((path.name, data[start + 11:start + 10 + size].decode("latin-1")))
        return 101

    def book_formats(self, book_id: int) -> list[str]:
        return self.formats

    def find_book_ids(self, names: list[str]) -> dict:
        return {names[0]: 71}

    def add_book_file(self, book_id: int, path: Path) -> None:
        pass

    def set_read_status(self, book_id: int, status: str) -> None:
        pass


def check_audiobook_twin() -> None:
    books = [{"title": f"Integration Book {i + 1:03d}", "author": "Integration Author",
              "file": f"integration-book-{i + 1:03d}.epub"} for i in range(80)]
    server = FakeTwinServer(["mp3"])
    result = seed.seed_non_epub_books(server, server, 1, books)
    twin = books[seed.AUDIOBOOK_TWIN]
    assert result["audiobook_id"] == 101 and result["mixed_id"] == 71, result
    # The tag must not carry the EPUB's exact title: the server would file it into that book.
    title = server.uploaded[0][1]
    assert title.startswith(twin["title"]) and title != twin["title"], title
    assert result["audiobook_title"] == title, result

    server = FakeTwinServer(["epub", "mp3"])
    try:
        seed.seed_non_epub_books(server, server, 1, books)
    except RuntimeError as error:
        assert "SEED-2" in str(error), error
    else:
        raise AssertionError("an audiobook filed into the EPUB twin was accepted")


def main() -> int:
    check_finalize_once()
    check_audiobook_twin()
    print("ok: finalize retry and audiobook twin checks")
    return 0


if __name__ == "__main__":
    sys.exit(main())
