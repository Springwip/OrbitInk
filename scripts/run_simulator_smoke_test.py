#!/usr/bin/env python3
"""Build and run the simulator smoke test against an isolated fs_ directory."""

from __future__ import annotations

import argparse
import contextlib
import functools
import hashlib
import http.server
import json
import os
import re
import shutil
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import zipfile
import zlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BOOK = ROOT / "test" / "epubs" / "test_reader_rendering_matrix.epub"
CRASH_PATTERNS = (
    "std::bad_alloc",
    "terminating due to uncaught exception",
    "Assertion failed",
    "Segmentation fault",
    "AddressSanitizer",
    "UndefinedBehaviorSanitizer",
)
THEMES = {
    "classic": 0,
    "lyra": 1,
    "lyra-extended": 2,
    "lyra_extended": 2,
    "lyra3": 2,
    "lyra-3-covers": 2,
    "roundedraff": 3,
    "rounded-raff": 3,
    "lyra-carousel": 4,
    "lyra_carousel": 4,
    "carousel": 4,
    "dashboard": 6,
    "cover-grid": 7,
    "bookorbit": 8,
}


def dictzip_bytes(data: bytes, chunk_length: int = 60000) -> bytes:
    """Create a real dictzip RA fixture with independently readable chunks."""
    compressor = zlib.compressobj(wbits=-15)
    chunks = [compressor.compress(data[pos:pos + chunk_length]) + compressor.flush(zlib.Z_FULL_FLUSH)
              for pos in range(0, len(data), chunk_length)]
    table = struct.pack("<HHH", 1, chunk_length, len(chunks))
    table += b"".join(struct.pack("<H", len(chunk)) for chunk in chunks)
    extra = b"RA" + struct.pack("<H", len(table)) + table
    return (b"\x1f\x8b\x08\x04" + b"\0" * 6 + struct.pack("<H", len(extra)) + extra
            + b"".join(chunks) + compressor.flush(zlib.Z_FINISH)
            + struct.pack("<II", zlib.crc32(data), len(data)))


def program_path(env_name: str) -> Path:
    build_dir = Path(os.environ.get("PLATFORMIO_BUILD_DIR", ROOT / ".pio" / "build"))
    return build_dir / env_name / "program"


def build_simulator(env_name: str) -> None:
    print(f"Building {env_name} simulator...", flush=True)
    proc = subprocess.run(["pio", "run", "-e", env_name, "-j1"], cwd=ROOT)
    if proc.returncode != 0:
        raise SystemExit(proc.returncode)


def prepare_fs(temp_root: Path, book: Path) -> str:
    books_dir = temp_root / "fs_" / "books"
    books_dir.mkdir(parents=True, exist_ok=True)

    target = books_dir / book.name
    shutil.copy2(book, target)
    return f"/books/{book.name}"


# Volumes of one series, for --series-search (beta.3 n° 3): neither title nor author names
# the series, so only a search that reads the series finds them. Volume 3 is missing and
# volume 4 has two editions, one beside volume 2 and one in another folder, for the
# end-of-book proposal (EOB-t): both editions, the missing volume named, no duplicate.
SERIES_SEARCH_BOOKS = (
    ("series-search-a.epub", "Harbour Lights", "Ada Smoke", "Northern Tides", "1"),
    ("series-search-b.epub", "Quiet Water", "Ada Smoke", "Northern Tides", "2"),
    ("series-search-c.epub", "Under Ice", "Ada Smoke", "Northern Tides", "4"),
    ("annex/series-search-d.epub", "Under Ice Large Print", "Ada Smoke", "Northern Tides", "4"),
)


def write_series_epub(path: Path, title: str, author: str, series: str, index: str) -> None:
    """A minimal valid EPUB 2 whose OPF carries the calibre series and volume."""
    opf = f"""<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="uid">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/" xmlns:opf="http://www.idpf.org/2007/opf">
<dc:identifier id="uid">{path.stem}</dc:identifier><dc:title>{title}</dc:title>
<dc:creator opf:role="aut">{author}</dc:creator><dc:language>en</dc:language>
<meta name="calibre:series" content="{series}"/><meta name="calibre:series_index" content="{index}"/>
</metadata>
<manifest><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/>
<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest>
<spine toc="ncx"><itemref idref="c1"/></spine>
</package>"""
    ncx = f"""<?xml version="1.0" encoding="utf-8"?>
<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><head><meta name="dtb:uid" content="{path.stem}"/></head>
<docTitle><text>{title}</text></docTitle><navMap><navPoint id="p1" playOrder="1"><navLabel><text>One</text></navLabel>
<content src="c1.xhtml"/></navPoint></navMap></ncx>"""
    chapter = f"""<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml"><head><title>{title}</title></head>
<body><h1>{title}</h1><p>A short volume of a smoke-test series.</p></body></html>"""
    container = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>"""
    with zipfile.ZipFile(path, "w") as epub:
        epub.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        for name, body in (("META-INF/container.xml", container), ("content.opf", opf), ("toc.ncx", ncx),
                           ("c1.xhtml", chapter)):
            epub.writestr(name, body, compress_type=zipfile.ZIP_DEFLATED)


def prepare_asset_mock(temp_root: Path, snapshot: str | None) -> Path:
    """Copy immutable producer bytes into a disposable mock, or make local fixtures.

    Hyphenation packs only: interface languages are built into the firmware.
    Preserve full snapshot paths for companions. Never mutate
    the supplied snapshot and never qualify TLS/publication with this transport.
    """
    mock = temp_root / "asset-http-mock"
    catalogs = mock / "catalogs" / "stable"
    catalogs.mkdir(parents=True)
    if snapshot:
        source = Path(snapshot).resolve()
        if source.is_file():
            source = source.parent
        if not (source / "snapshot.json").is_file():
            raise ValueError("--asset-snapshot must name one snapshot directory or snapshot.json")
        kinds = (("hyphenation", "cphyph"),)
        for kind, extension in kinds:
            catalog_file = source / "catalogs" / "stable" / f"{kind}.json"
            catalog = json.loads(catalog_file.read_bytes())
            for entry in catalog["entries"]:
                if not re.fullmatch(r"[0-9a-f]{64}", entry["sha256"]) or not 0 < entry["bytes"] <= 262144:
                    raise ValueError("Snapshot contains an invalid digest or payload size")
                payload = source / kind / f"{entry['sha256']}.{extension}"
                data = payload.read_bytes()
                if len(data) != entry["bytes"] or hashlib.sha256(data).hexdigest() != entry["sha256"]:
                    raise ValueError(f"Snapshot payload mismatch: {payload}")
                destination = mock / "snapshots" / catalog["revision"] / kind / payload.name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(payload, destination)
            shutil.copy2(catalog_file, catalogs / catalog_file.name)
        # Derive each recipient closure from both exact indexes, including
        # opaque source archives. This fixture validator never approves a release.
        indexes = {}
        for name in ("notices.json", "sources.json"):
            raw = (source / name).read_bytes()
            if not 0 < len(raw) <= 2097152:
                raise ValueError("Companion index exceeds bound")
            indexes[name] = json.loads(raw)
        for kind, _ in kinds:
            catalog = json.loads((catalogs / f"{kind}.json").read_bytes())
            prefix = f"snapshots/{catalog['revision']}/"
            for name in indexes:
                target = mock / prefix / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source / name, target)
            for entry in catalog["entries"]:
                references = {}
                total = 0
                for index in indexes.values():
                    files = index[kind][entry["code"]]["files"]
                    if not 0 < len(files) <= 16:
                        raise ValueError("Selected companion list exceeds bound")
                    for ref in files:
                        path = ref["path"]
                        if (len(path) > 240 or not path.startswith(prefix + "source/") or
                            not re.fullmatch(r"[A-Za-z0-9._/-]+", path) or
                            any(part in ("", ".", "..") for part in path.split("/")) or
                            not re.fullmatch(r"[0-9a-f]{64}", ref["sha256"]) or
                            not 0 < ref["bytes"] <= 2097152):
                            raise ValueError("Invalid companion reference")
                        total += ref["bytes"]
                        if path in references and references[path] != ref:
                            raise ValueError("Conflicting companion references")
                        references[path] = ref
                if len(references) > 32 or total > 8388608:
                    raise ValueError("Companion closure exceeds bound")
                expected = temp_root / "asset-expected" / f"{kind}-{entry['code']}.txt"
                expected.parent.mkdir(exist_ok=True)
                lines = []
                for path, ref in references.items():
                    original = source / path.removeprefix(prefix)
                    data = original.read_bytes()
                    if len(data) != ref["bytes"] or hashlib.sha256(data).hexdigest() != ref["sha256"]:
                        raise ValueError(f"Companion mismatch: {original}")
                    target = mock / path
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(original, target)
                    lines.append(path.removeprefix(prefix))
                expected.write_text("\n".join([*lines, "notices.json", "sources.json"]) + "\n")
        print(f"Asset smoke uses copied, unpublished snapshot and complete indexed companions: {source}", flush=True)
    else:
        from package_hyphenation import CODES, pack_bytes
        # Any fixed 40-hex revision: the mock catalog is local and never published.
        revision = hashlib.sha1(b"simulator-local-fixture").hexdigest()
        common = {"schema": 1, "channel": "stable", "revision": revision,
                  "format": 1, "requires": 0, "notices": "notices.json", "sources": "sources.json"}
        hyphenation = dict(common, kind="hyphenation", entries=[])
        for code in CODES:
            data = pack_bytes(code)
            digest = hashlib.sha256(data).hexdigest()
            (mock / f"{digest}.cphyph").write_bytes(data)
            hyphenation["entries"].append({"code": code, "bytes": len(data), "sha256": digest})
        (catalogs / "hyphenation.json").write_text(json.dumps(hyphenation, ensure_ascii=False, separators=(",", ":")))
        revision = common["revision"]
        prefix = f"snapshots/{revision}/"
        notice = b"TEST-ONLY functional fixture; not a distributable source/license arrangement.\n"
        path = prefix + "source/TEST-ONLY.txt"
        target = mock / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(notice)
        ref = {"path": path, "bytes": len(notice), "sha256": hashlib.sha256(notice).hexdigest()}
        index = {"hyphenation": {entry["code"]: {"files": [ref]} for entry in hyphenation["entries"]}}
        for name in ("notices.json", "sources.json"):
            (mock / prefix / name).write_text(json.dumps(index, separators=(",", ":")))
        for entry in hyphenation["entries"]:
            payload = mock / f"{entry['sha256']}.cphyph"
            destination = mock / prefix / "hyphenation" / payload.name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(payload, destination)
            expected = temp_root / "asset-expected" / f"hyphenation-{entry['code']}.txt"
            expected.parent.mkdir(exist_ok=True)
            expected.write_text("source/TEST-ONLY.txt\nnotices.json\nsources.json\n")
        print("Asset smoke uses disposable working-source fixtures, not a release snapshot", flush=True)
    return mock


def sign_asset_mock(mock: Path, temp_root: Path) -> str:
    """Sign every catalog the mock serves, as the release workflows do, with a throwaway key.

    Returns the public key the simulator is told to trust (ORBITINK_SIM_ASSET_CATALOG_KEY).
    Call it once the catalogs are final: a later edit voids their signatures.
    """
    from export_pages_language_assets import SIGNATURE_SUFFIX, envelope, public_key_hex
    key = temp_root / "asset-catalog-key.pem"
    subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", str(key)],
                   check=True, capture_output=True)
    for path in (mock / "catalogs").rglob("*.json"):
        data = path.read_bytes()
        catalog = json.loads(data)
        snapshot = mock / "snapshots" / catalog["revision"]
        if not (snapshot / "notices.json").is_file() or not (snapshot / "sources.json").is_file():
            continue  # left unsigned: the firmware refuses it, as it would a broken release
        path.with_name(path.name + SIGNATURE_SUFFIX).write_bytes(envelope(
            catalog["kind"], data, (snapshot / "notices.json").read_bytes(),
            (snapshot / "sources.json").read_bytes(), key))
    return public_key_hex(key)


ASSET_HOST = "springwip.github.io"  # ASSET_DOWNLOAD_BASE_URL in AssetDownloadActivity.cpp
ASSET_PATH = "/OrbitInk-Assets/hyphenation/"


class AssetMockHandler(http.server.SimpleHTTPRequestHandler):
    """Serves the mock as the asset site serves the hyphenation folder; any other URL is a 404."""

    protocol_version = "HTTP/1.1"  # connections are kept, as on the real site

    def send_head(self):
        if not self.path.startswith(ASSET_PATH) or self.path.endswith("/"):
            self.send_error(404)
            return None
        self.path = self.path.removeprefix(ASSET_PATH.rstrip("/"))
        return super().send_head()

    def log_message(self, *args) -> None:
        pass


@contextlib.contextmanager
def serve_asset_mock(mock: Path, temp_root: Path):
    """Serve the mock over https on a local port, with a throwaway certificate for the asset host.

    Yields the environment that sends every https connection of the simulator there, so a run never
    reaches the Internet: a host other than ASSET_HOST fails the certificate check.
    """
    key, certificate = temp_root / "asset-server-key.pem", temp_root / "asset-server.pem"
    subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes",
                    "-keyout", str(key), "-out", str(certificate), "-days", "2", "-subj", f"/CN={ASSET_HOST}",
                    "-addext", f"subjectAltName=DNS:{ASSET_HOST}"], check=True, capture_output=True)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(certificate, key)
    handler = functools.partial(AssetMockHandler, directory=str(mock))
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        # The handshake runs in the connection's own thread, at its first read.
        server.socket = context.wrap_socket(server.socket, server_side=True, do_handshake_on_connect=False)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            yield {"ORBITINK_SIM_HTTPS_PORT": str(server.server_port), "ORBITINK_SIM_TRUSTED_ROOTS": str(certificate)}
        finally:
            server.shutdown()


def make_anchor_fixture(source: Path, out_dir: Path) -> Path:
    """T-ANCHOR fixture: chapter 2 of the source book gains a few pages of text, then a
    paragraph id and a <span> id as link targets."""
    import zipfile
    out_dir.mkdir(parents=True, exist_ok=True)
    target = out_dir / "anchors.epub"
    filler = "".join(
        f"<p>Filler paragraph {n} keeps the link targets a few pages into the chapter, so a jump that "
        "misses them lands on an earlier page with different words on it.</p>\n" for n in range(1, 25))
    targets = ('<p id="orbit-p-note">ORBITPNOTE paragraph target.</p>\n'
               '<p>Text before the span. <span id="orbit-span-note">ORBITSPANNOTE</span> span target.</p>\n')
    with zipfile.ZipFile(source) as src, zipfile.ZipFile(target, "w") as dst:
        for info in src.infolist():
            data = src.read(info.filename)
            if info.filename.endswith("chapter2.xhtml"):
                data = data.replace(b"</body>", (filler + targets + "</body>").encode())
            dst.writestr(info, data, compress_type=zipfile.ZIP_STORED if info.filename == "mimetype"
                         else zipfile.ZIP_DEFLATED)
    return target


def gray_png(width: int, height: int, shade: int) -> bytes:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = b"".join(b"\0" + bytes([shade if (x // 20 + y // 20) % 2 else 255 for x in range(width)])
                    for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def make_resilience_fixture(out_dir: Path, name: str = "resilience.epub", extra_chapters: int = 0) -> Path:
    """T-KEEP fixture: a long text chapter, a chapter of pictures alone (written without any
    space between the tags, as conversion tools do), and a chapter of notes."""
    out_dir.mkdir(parents=True, exist_ok=True)
    target = out_dir / name
    pictures = 6

    def page(body: str) -> str:
        return ('<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml"><head><title>T</title>'
                f"</head><body>{body}</body></html>")

    text = "".join(f"<p>Paragraph {n} of the long chapter. " + " ".join(
        f"word{n}x{w}" for w in range(12 + n * 37 % 90)) + ".</p>" for n in range(1, 90))
    chapters = {
        1: page("<h1>First</h1><p>A short chapter.</p>"),
        2: page("<h1>Second</h1>" + text + '<p><a href="chapter4.xhtml#note">1</a></p>'),
        3: page("".join(f'<div><img src="p{n}.png" alt=""/></div>' for n in range(pictures))),
        4: page("<h1>Notes</h1>" + "<p>Other notes come first and fill the page.</p>" * 30
                + '<p id="note">The note itself.</p>'),
        5: page("<h1>Last</h1><p>The end.</p>"),
    }
    for n in range(6, 6 + extra_chapters):
        chapters[n] = page(f"<h1>Added {n}</h1><p>A chapter of the next edition.</p>")
    items = "".join(f'<item id="c{n}" href="chapter{n}.xhtml" media-type="application/xhtml+xml"/>' for n in chapters)
    items += "".join(f'<item id="p{n}" href="p{n}.png" media-type="image/png"/>' for n in range(pictures))
    opf = ('<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">'
           '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">keep</dc:identifier>'
           "<dc:title>Resilience</dc:title><dc:language>en</dc:language></metadata><manifest>"
           '<item id="nav" href="nav.xhtml" properties="nav" media-type="application/xhtml+xml"/>'
           f"{items}</manifest><spine>" + "".join(f'<itemref idref="c{n}"/>' for n in chapters) + "</spine></package>")
    nav = page('<nav xmlns:epub="http://www.idpf.org/2007/ops" epub:type="toc"><ol>' + "".join(
        f'<li><a href="chapter{n}.xhtml">Chapter {n}</a></li>' for n in chapters if n != 4) + "</ol></nav>")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("mimetype", "application/epub+zip", zipfile.ZIP_STORED)
        archive.writestr("META-INF/container.xml", '<?xml version="1.0"?><container version="1.0" '
                         'xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile '
                         'full-path="OEBPS/book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        archive.writestr("OEBPS/book.opf", opf)
        archive.writestr("OEBPS/nav.xhtml", nav)
        for n, body in chapters.items():
            archive.writestr(f"OEBPS/chapter{n}.xhtml", body)
        for n in range(pictures):
            archive.writestr(f"OEBPS/p{n}.png", gray_png(600, 800, n * 30))
    return target


def lengthen_first_chapter(book: Path) -> None:
    """The clipping checks need a second page in the first chapter, whatever the screen."""
    with zipfile.ZipFile(book) as archive:
        entries = [(info, archive.read(info)) for info in archive.infolist()]
    filler = b"<p>One more paragraph fills the page to the bottom, so that the chapter runs onto another.</p>\n" * 12
    with zipfile.ZipFile(book, "w") as archive:
        for info, data in entries:
            if info.filename.endswith("chapter1.xhtml"):
                data = data.replace(b"</body>", filler + b"</body>")
            archive.writestr(info, data)


def run_smoke(args: argparse.Namespace) -> int:
    book = Path(args.book).resolve()
    if args.reader_anchors:
        book = make_anchor_fixture(book, Path(args.reader_anchors).resolve())
    if args.reader_prerender:
        # The same long text-only chapter 2 as T-ANCHOR.
        book = make_anchor_fixture(book, Path(args.reader_prerender).resolve())
    if args.reader_resilience:
        book = make_resilience_fixture(Path(args.reader_resilience).resolve())
    if not book.exists():
        print(f"Smoke test book not found: {book}", file=sys.stderr)
        return 2

    if args.build:
        build_simulator(args.env)

    program = program_path(args.env)
    if not program.exists():
        print(f"Simulator binary not found: {program}", file=sys.stderr)
        print(f"Run: pio run -e {args.env}", file=sys.stderr)
        return 2

    with tempfile.TemporaryDirectory(prefix="crossink-sim-smoke-") as temp_dir_name:
        temp_root = Path(temp_dir_name)
        simulator_book_path = prepare_fs(temp_root, book)
        # Lexend Deca is an SD resource pack on scalable builds; install it like a
        # user would so the reader and its fallback checks see the real layout.
        subprocess.run([sys.executable, str(ROOT / "scripts" / "build_lexend_pack.py"), str(temp_root / "fs_")],
                       check=True, stdout=subprocess.DEVNULL)

        if args.custom_sleep_images:
            # Small square with black/white halves: Fit needs centered margins,
            # Crop must fill the viewport, and both must scale the source up.
            size = 80
            pixels = b"".join(bytes([0 if x < size // 2 else 255]) * 3 for x in range(size)) * size
            header = struct.pack("<2sIHHIIIIHHIIIIII", b"BM", 54 + len(pixels), 0, 0, 54, 40,
                                 size, size, 1, 24, 0, len(pixels), 0, 0, 0, 0)
            (temp_root / "fs_" / "sleep-test.bmp").write_bytes(header + pixels)
            (temp_root / "fs_" / "sleep-replacement.bmp").write_bytes(header + bytes(255 - b for b in pixels))
            for name, png in packed_sleep_pngs().items():
                (temp_root / "fs_" / f"sleep-{name}.png").write_bytes(png)
            # A phone-sized photo with the same halves.
            shutil.copy(ROOT / "test/jpeg_decoder/fixtures/photo-4032x3024.jpg", temp_root / "fs_" / "sleep-photo.jpg")
        if args.font_dir:
            shutil.copytree(Path(args.font_dir), temp_root / "fs_" / "fonts", dirs_exist_ok=True)
        env = os.environ.copy()
        if args.ruled_lines:
            env["ORBITINK_SIMULATOR_SMOKE_RULED_LINES"] = "1"
        if args.text_darkness:
            env["ORBITINK_SIMULATOR_SMOKE_TEXT_DARKNESS"] = "1"
        if args.touch_availability:
            env["ORBITINK_SIMULATOR_SMOKE_TOUCH_AVAILABILITY"] = "1"
        if args.sleep_screen_colors:
            env["ORBITINK_SIMULATOR_SMOKE_SLEEP_SCREEN_COLORS"] = "1"
        if args.sleep_screen_captures:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.sleep_screen_captures).resolve())
        if args.custom_sleep_images:
            env["ORBITINK_SIMULATOR_SMOKE_CUSTOM_SLEEP_IMAGES"] = "1"
            if args.about_captures:
                env["ORBITINK_UPSTREAM_FEATURE_CAPTURES"] = str(Path(args.about_captures).resolve())
        if args.font_browser_return:
            env["ORBITINK_SIMULATOR_SMOKE_FONT_BROWSER_RETURN"] = "1"
            env["CROSSPOINT_SIM_SILENT_REBOOT_MAGIC"] = str(0xC1EAB007)
            env["CROSSPOINT_SIM_SILENT_REBOOT_TARGET"] = "7"  # Manage Fonts minimal boot
            env["CROSSPOINT_SIM_SILENT_REBOOT_PAYLOAD"] = "0"
            settings = temp_root / "fs_" / ".orbitink" / "crossink-settings.json"
            settings.parent.mkdir(parents=True, exist_ok=True)
            settings.write_text(json.dumps({"sdFontFamilyName": args.font_family, "fontSize": 12}))
        if args.dictionary_hints:
            env["ORBITINK_SIMULATOR_SMOKE_DICTIONARY_HINTS"] = "1"
        if args.unicode_spaces:
            env["ORBITINK_SIMULATOR_SMOKE_UNICODE_SPACES"] = "1"
        if args.reader_status_bars:
            # T-BAR: the reader's status bars over a settings matrix, captured as PGM files.
            env["ORBITINK_SIMULATOR_SMOKE_READER_STATUS_BARS"] = "1"
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.reader_status_bars).resolve())
        if args.reader_opening:
            # T-OPEN: chapter openings (cold, cached, deep, full-section, cancelled), plus captures.
            out = Path(args.reader_opening).resolve()
            out.mkdir(parents=True, exist_ok=True)
            env["ORBITINK_SIMULATOR_SMOKE_READER_OPENING"] = str(out / "opening.txt")
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(out)
        if args.reader_anchors:
            # T-ANCHOR: full jumps to paragraph and <span> ids, plus captures.
            out = Path(args.reader_anchors).resolve()
            env["ORBITINK_SIMULATOR_SMOKE_READER_ANCHORS"] = str(out / "anchors.txt")
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(out)
        if args.reader_prerender:
            # T-PRE: pages shown from the prerender equal pages drawn by a repaint.
            out = Path(args.reader_prerender).resolve()
            env["ORBITINK_SIMULATOR_SMOKE_READER_PRERENDER"] = str(out / "prerender.txt")
        if args.reader_resilience:
            # T-KEEP: the reading place across layouts, links and reopening, and card errors.
            # Its value: the edition that replaces the book from a computer during the run.
            env["ORBITINK_SIMULATOR_SMOKE_READER_RESILIENCE"] = str(
                make_resilience_fixture(Path(args.reader_resilience).resolve(), "resilience-next.epub", 2))
        if args.reader_positions:
            # T-POS: BookOrbit positions minted for bookmarks and highlights, plus page captures.
            out = Path(args.reader_positions).resolve()
            out.mkdir(parents=True, exist_ok=True)
            env["ORBITINK_SIMULATOR_SMOKE_READER_POSITIONS"] = str(out / "positions.txt")
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(out)
        factory_flash = None
        if args.factory_flash:
            factory_flash = temp_root / "language-flash.bin"
            factory_flash.write_bytes(b"\xa5" * 0x14000)
            env["ORBITINK_LANGUAGE_FLASH"] = str(factory_flash)
        if args.asset_downloads:
            env["ORBITINK_SIMULATOR_SMOKE_ASSET_DOWNLOADS"] = "1"
            env["ORBITINK_ASSET_SMOKE_STAGE"] = "0"
            env.pop("ORBITINK_ASSET_SMOKE_EMPTY_CATALOG", None)
            env["CROSSINK_SIM_HTTP_MOCK_ROOT"] = str(prepare_asset_mock(temp_root, args.asset_snapshot))
            if args.asset_empty_catalog:
                catalog_path = Path(env["CROSSINK_SIM_HTTP_MOCK_ROOT"]) / "catalogs/stable/hyphenation.json"
                catalog = json.loads(catalog_path.read_bytes())
                catalog["entries"] = []
                catalog_path.write_text(json.dumps(catalog, ensure_ascii=False, separators=(",", ":")))
                env["ORBITINK_ASSET_SMOKE_EMPTY_CATALOG"] = "1"
            env["ORBITINK_SIM_ASSET_CATALOG_KEY"] = sign_asset_mock(Path(env["CROSSINK_SIM_HTTP_MOCK_ROOT"]), temp_root)
            env["CROSSPOINT_SIM_WIFI_NETWORKS"] = "asset-smoke:-40:open"
            env["ORBITINK_LANGUAGE_FLASH"] = str(temp_root / "language-flash.bin")
            if args.asset_captures:
                env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.asset_captures).resolve())
        if args.hyphenation:
            from package_hyphenation import pack_bytes
            # Only the disposable fixture changes: exercise the reader's book
            # language independently of the selected interface language.
            target = temp_root / "fs_" / simulator_book_path.lstrip("/")
            updated = target.with_suffix(".hyphenation.epub")
            languages = 0
            with zipfile.ZipFile(target) as source, zipfile.ZipFile(updated, "w") as destination:
                for entry in source.infolist():
                    data = source.read(entry)
                    if entry.filename.endswith(".opf"):
                        data, found = re.subn(rb"(<dc:language[^>]*>).*?(</dc:language>)",
                                             rb"\g<1>de-DE\g<2>", data, flags=re.S)
                        languages += found
                    destination.writestr(entry, data)
            if not languages:
                raise ValueError("Hyphenation smoke fixture needs dc:language metadata")
            updated.replace(target)
            packs = temp_root / "fs_" / ".orbitink" / "hyphenation"
            packs.mkdir(parents=True, exist_ok=True)
            data = pack_bytes("de")
            (packs / "hyph-de.cphyph").write_bytes(data)
            (packs / "hyph-es.cphyph").write_bytes(data)  # mismatched header identity
            env["ORBITINK_SIMULATOR_SMOKE_HYPHENATION"] = "1"
            env["ORBITINK_HYPHENATION_SMOKE_UI"] = "EN"
        if args.hyphenation_captures:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.hyphenation_captures).resolve())
        if args.detailed_trace:
            env["ORBITINK_SIMULATOR_SMOKE_DETAILED_TRACE"] = "1"
        if args.pagination_fingerprint:
            env["ORBITINK_SIMULATOR_SMOKE_PAGINATION_FINGERPRINT"] = str(Path(args.pagination_fingerprint).resolve())
        if args.time_zone:
            env["ORBITINK_SIMULATOR_SMOKE_TIME_ZONE"] = "1"
            # The zone guess depends on the date: boot on 15 December 2026, 09:00 UTC (winter).
            env["ORBITINK_SIM_FROZEN_UTC"] = "1797325200"
            # Settings saved by beta.2: a fixed UTC+1 offset and no time zone yet.
            settings = temp_root / "fs_" / ".orbitink" / "crossink-settings.json"
            settings.parent.mkdir(parents=True, exist_ok=True)
            settings.write_text(json.dumps({"clockUtcOffsetQ": 52}))
        if args.time_picker:
            env["ORBITINK_SIMULATOR_SMOKE_TIME_PICKER"] = "1"
        if args.list_focus:
            env["ORBITINK_SIMULATOR_SMOKE_LIST_FOCUS"] = "1"
        if args.series_search:
            env["ORBITINK_SIMULATOR_SMOKE_SERIES_SEARCH"] = "1"
            for name, title, author, series, index in SERIES_SEARCH_BOOKS:
                target = temp_root / "fs_" / "books" / name
                target.parent.mkdir(parents=True, exist_ok=True)
                write_series_epub(target, title, author, series, index)
        if args.wifi_list_focus:
            env["ORBITINK_SIMULATOR_SMOKE_WIFI_LIST_FOCUS"] = "1"
            env["CROSSPOINT_SIM_WIFI_NETWORKS"] = "smoke-secured:-45;smoke-saved:-60;smoke-open:-70:open;smoke-saved-open:-75:open"
            crosspoint = temp_root / "fs_" / ".orbitink"
            crosspoint.mkdir(parents=True, exist_ok=True)
            (crosspoint / "wifi.json").write_text(
                json.dumps({"credentials": [{"ssid": "smoke-saved", "password": "smoke-password"}, {"ssid": "smoke-saved-open"}]})
            )
        if args.screen_calibration or args.theme_calibration:
            env["ORBITINK_SIMULATOR_SMOKE_CALIBRATION"] = "1"
            env["ORBITINK_CALIBRATION_PATH"] = str(temp_root / "device-calibration.nvs")
        if args.theme_calibration:
            # Add a real cover to the disposable book so this mode exercises
            # thumbnail generation as well as the injected pixel-pattern artwork.
            target = temp_root / "fs_" / simulator_book_path.lstrip("/")
            with zipfile.ZipFile(target) as archive:
                entries = [(info, archive.read(info)) for info in archive.infolist()]
            width, height = 300, 450
            raw = b"".join(b"\0" + bytes([y * 255 // (height - 1)]) * width for y in range(height))
            def png_chunk(kind: bytes, data: bytes) -> bytes:
                return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
            png = (b"\x89PNG\r\n\x1a\n" +
                   png_chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0)) +
                   png_chunk(b"IDAT", zlib.compress(raw)) + png_chunk(b"IEND", b""))
            with zipfile.ZipFile(target, "w") as archive:
                for info, data in entries:
                    if info.filename.endswith(".opf"):
                        text = data.decode("utf-8").replace("cover-image", "")
                        text = re.sub(r'<meta\b[^>]*name=[\'"]cover[\'"][^>]*/>', "", text)
                        text = text.replace("</metadata>", '<meta name="cover" content="dashboard-cover"/></metadata>')
                        text = text.replace("</manifest>", '<item id="dashboard-cover" href="dashboard-cover.png" '
                                            'media-type="image/png" properties="cover-image"/></manifest>')
                        data = text.encode("utf-8")
                        archive.writestr(str(Path(info.filename).parent / "dashboard-cover.png"), png)
                    archive.writestr(info, data)
            env["ORBITINK_SIMULATOR_SMOKE_THEME_CALIBRATION"] = "1"
        if args.status_bar_lifecycle:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_LIFECYCLE"] = "1"
        if args.chapter_percentage:
            env["ORBITINK_SIMULATOR_SMOKE_CHAPTER_PERCENTAGE"] = "1"
        if args.centered_status_bar:
            env["ORBITINK_SIMULATOR_SMOKE_CENTERED_STATUS_BAR"] = "1"
        if args.status_bar_feature:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_FEATURE"] = "1"
        if args.status_bar_captures:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.status_bar_captures).resolve())
        if args.clipping_selection:
            lengthen_first_chapter(temp_root / "fs_" / simulator_book_path.lstrip("/"))
            env["ORBITINK_SIMULATOR_SMOKE_CLIPPING_SELECTION"] = "1"
        if args.dictionary or args.clipping_selection:
            dictionary = temp_root / "fs_" / "dictionary-smoke"
            dictionary.mkdir()
            words = sorted(["accord", "aime", "après", "d'accord", "est", "histoire", "inspecteur", "école"])
            index = bytearray()
            definitions = bytearray()
            for word in words:
                definition = f"Definition of {word}".encode()
                index.extend(word.encode() + b"\0" + struct.pack(">II", len(definitions), len(definition)))
                definitions.extend(definition)
            (dictionary / "dict.idx").write_bytes(index)
            if args.dictionary_dictzip:
                (dictionary / "dict.dict.dz").write_bytes(dictzip_bytes(definitions))
            else:
                (dictionary / "dict.dict").write_bytes(definitions)
            (dictionary / "dict.ifo").write_text(
                "StarDict's dict ifo file\nversion=2.4.2\nbookname=French smoke\n"
                f"wordcount={len(words)}\nidxfilesize={len(index)}\nsametypesequence=m\n"
            )
            if args.clipping_selection:
                fallback = temp_root / "fs_" / "Fallback"
                fallback.mkdir()
                definition = b"Definition from the fallback dictionary."
                (fallback / "dict.dict").write_bytes(definition)
                (fallback / "dict.idx").write_bytes(b"the\0" + struct.pack(">II", 0, len(definition)))
                (fallback / "dict.syn").write_bytes(b"bottom\0" + struct.pack(">I", 0))
                (fallback / "dict.ifo").write_text("StarDict's dict ifo file\nsametypesequence=m\n")
            if args.dictionary and not args.clipping_selection:
                env["ORBITINK_SIMULATOR_SMOKE_DICTIONARY"] = "1"
        if args.dictionary_dictzip:
            env["ORBITINK_SIMULATOR_SMOKE_DICTZIP"] = "1"
            compressed_dictionary = temp_root / "fs_" / ".dictionaries" / "Dictzip"
            compressed_dictionary.mkdir(parents=True)
            definitions = b"Dictionary power button paging keeps this definition readable.\n" * 60
            (compressed_dictionary / "dict.dict.dz").write_bytes(dictzip_bytes(definitions))
            (compressed_dictionary / "dict.idx").write_bytes(b"Paging\0" + struct.pack(">II", 0, len(definitions)))
            (compressed_dictionary / "dict.ifo").write_text("StarDict's dict ifo file\nsametypesequence=m\n")
        if args.dictionary_paging:
            env["ORBITINK_SIMULATOR_SMOKE_DICTIONARY_PAGING"] = "1"
        if args.font_dir and args.font_family:
            env["ORBITINK_SIMULATOR_SMOKE_ISOLATED_FONTS"] = "1"
        if args.font_family:
            env["ORBITINK_SIMULATOR_SMOKE_FONT_FAMILY"] = args.font_family
        if args.reader_font_layout:
            env["ORBITINK_SIMULATOR_SMOKE_READER_FONT_LAYOUT"] = "1"
        if args.font_cache_identity:
            env["ORBITINK_SIMULATOR_SMOKE_FONT_CACHE_IDENTITY"] = "1"
        if args.c3_font_sizes:
            env["ORBITINK_SIMULATOR_SMOKE_C3_FONT_SIZES"] = "1"
        if args.cpfont_heading_sizes:
            env["ORBITINK_SIMULATOR_SMOKE_CPFONT_HEADINGS"] = "1"
        if args.font_size_book:
            env["ORBITINK_SIMULATOR_SMOKE_FONT_SIZE_BOOK"] = "1"
            env["ORBITINK_SIMULATOR_SMOKE_FONT_SIZE_INITIAL"] = args.font_size_initial
        if args.gesture_shortcuts:
            env["ORBITINK_SIMULATOR_SMOKE_GESTURE_SHORTCUTS"] = "1"
        if args.font_recovery:
            env["ORBITINK_SIMULATOR_SMOKE_FONT_RECOVERY"] = "1"
        env["ORBITINK_SIMULATOR_SMOKE_TEST"] = "1"
        if args.wifi_transmit_power:
            env["ORBITINK_SIMULATOR_SMOKE_WIFI_POWER"] = "1"
        if args.image_display:
            env["ORBITINK_SIMULATOR_SMOKE_IMAGE_DISPLAY"] = "1"
        if args.tilt_settings:
            env["ORBITINK_SIMULATOR_SMOKE_TILT_SETTINGS"] = "1"
        if args.receive_folder:
            env["ORBITINK_SIMULATOR_SMOKE_RECEIVE_FOLDER"] = "1"
        if args.file_selection:
            env["ORBITINK_SIMULATOR_SMOKE_FILE_SELECTION"] = "1"
        if args.receive_folder_captures:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.receive_folder_captures).resolve())
        env["ORBITINK_SIMULATOR_SMOKE_BOOK"] = simulator_book_path
        env["ORBITINK_SIMULATOR_SMOKE_PAGE_TURNS"] = str(args.page_turns)
        if args.home_drawer_sync_return:
            env["ORBITINK_SIMULATOR_SMOKE_HOME_DRAWER_SYNC_RETURN"] = "1"
        if args.reader_top_drawer:
            env["ORBITINK_SIMULATOR_SMOKE_READER_TOP_DRAWER"] = "1"
        if args.frontlight_sync:
            env["ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_SYNC"] = "1"
        if args.frontlight_layout:
            env["ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_LAYOUT"] = "1"
        if args.frontlight_captures:
            capture_dir = Path(args.frontlight_captures).resolve()
            capture_dir.mkdir(parents=True, exist_ok=True)
            env["ORBITINK_SIMULATOR_SMOKE_FRONTLIGHT_CAPTURES"] = str(capture_dir)
        if args.opds_catalog:
            env["ORBITINK_SIMULATOR_SMOKE_OPDS_CATALOG"] = "1"
        if args.redraw_touches:
            env["ORBITINK_SIMULATOR_SMOKE_REDRAW_TOUCHES"] = "1"
        if args.support_export:
            env["ORBITINK_SIMULATOR_SMOKE_SUPPORT_EXPORT"] = "1"
        if args.bookmarks:
            env["ORBITINK_SIMULATOR_SMOKE_BOOKMARKS"] = "1"
        if args.clipping_metadata:
            env["ORBITINK_SIMULATOR_SMOKE_CLIPPING_METADATA"] = "1"
            env["ORBITINK_SIMULATOR_SMOKE_SECOND_BOOK"] = str(ROOT / "test" / "epubs" / "test_block_font_sizes.epub")
        if args.about:
            env["ORBITINK_SIMULATOR_SMOKE_ABOUT"] = "1"
        if args.release_notes:
            env["ORBITINK_SIMULATOR_SMOKE_RELEASE_NOTES"] = "1"
        if args.about_captures:
            env["ORBITINK_SIMULATOR_SMOKE_STATUS_BAR_CAPTURES"] = str(Path(args.about_captures).resolve())
        if args.settings_back:
            env["ORBITINK_SIMULATOR_SMOKE_SETTINGS_BACK"] = "1"
        if args.interval_layout:
            env["ORBITINK_SIMULATOR_SMOKE_INTERVAL_LAYOUT"] = "1"
        if args.menu_orientation:
            env["ORBITINK_SIMULATOR_SMOKE_MENU_ORIENTATION"] = "1"
        if args.home_swipe:
            env["ORBITINK_SIMULATOR_SMOKE_HOME_SWIPE"] = "1"
        if args.home_themes:
            env["ORBITINK_SIMULATOR_SMOKE_HOME_THEMES"] = "1"
        if args.theme:
            env["ORBITINK_SIMULATOR_SMOKE_THEME"] = str(THEMES[args.theme])
        if args.headless:
            env.setdefault("SDL_VIDEODRIVER", "dummy")

        print(f"Running simulator smoke test with isolated fs_: {temp_root / 'fs_'}", flush=True)
        assets = contextlib.nullcontext({})
        if args.asset_downloads:
            assets = serve_asset_mock(Path(env["CROSSINK_SIM_HTTP_MOCK_ROOT"]), temp_root)
        with assets as asset_env:
            proc = subprocess.run(
                [str(program)],
                cwd=temp_root,
                env=env | asset_env,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                timeout=args.timeout if args.timeout is not None else (300 if args.asset_downloads or args.frontlight_layout else 180 if args.about or args.support_export else 120),
            )

        if factory_flash and factory_flash.read_bytes() != b"\xa5" * 0x14000:
            raise AssertionError("Factory partition was modified")

    print(proc.stdout, end="")

    if proc.returncode != 0:
        print(f"Simulator smoke test failed with exit code {proc.returncode}", file=sys.stderr)
        return proc.returncode

    for pattern in CRASH_PATTERNS:
        if pattern in proc.stdout:
            print(f"Simulator smoke test output contained crash pattern: {pattern}", file=sys.stderr)
            return 2

    if "Simulator smoke test passed" not in proc.stdout:
        print("Simulator smoke test did not print its success marker", file=sys.stderr)
        return 2

    if args.text_darkness and "Simulator smoke test passed: text darkness" not in proc.stdout:
        print("Simulator did not complete text darkness checks", file=sys.stderr)
        return 2

    if args.file_selection and "Simulator smoke test passed: file selection" not in proc.stdout:
        print("Simulator did not complete file selection checks", file=sys.stderr)
        return 2

    if args.bookmarks and "Simulator smoke test passed: bookmarks" not in proc.stdout:
        print("Simulator did not complete bookmark checks", file=sys.stderr)
        return 2

    if args.wifi_transmit_power and "Simulator smoke test passed: Wi-Fi transmit power" not in proc.stdout:
        print("Simulator did not complete Wi-Fi transmit-power checks", file=sys.stderr)
        return 2

    if args.settings_back and "Simulator smoke test passed: settings back zones" not in proc.stdout:
        print("Simulator did not complete the Settings back-zone checks", file=sys.stderr)
        return 2

    if args.interval_layout and "Simulator smoke test passed: interval layout" not in proc.stdout:
        print("Simulator did not complete the interval layout checks", file=sys.stderr)
        return 2

    if args.menu_orientation and "Simulator smoke test passed: menu orientation" not in proc.stdout:
        print("Simulator did not complete the menu orientation checks", file=sys.stderr)
        return 2

    if args.release_notes and "Simulator smoke test passed: release notes" not in proc.stdout:
        print("Simulator did not complete the release notes checks", file=sys.stderr)
        return 2

    if args.clipping_metadata and "Simulator smoke test passed: clipping metadata" not in proc.stdout:
        print("Simulator did not complete clipping metadata checks", file=sys.stderr)
        return 2

    if args.clipping_selection and "Simulator smoke test passed: touch clipping actions" not in proc.stdout:
        print("Simulator did not complete the touch clipping checks", file=sys.stderr)
        return 2

    asset_marker = ("Simulator smoke test passed: empty catalog" if args.asset_empty_catalog else
                    "Simulator smoke test passed: asset downloads")
    if args.asset_downloads and asset_marker not in proc.stdout:
        print("Simulator did not complete asset download integration checks", file=sys.stderr)
        return 2

    if args.font_recovery and "Simulator smoke test passed: font recovery" not in proc.stdout:
        print("Simulator did not complete the font recovery checks", file=sys.stderr)
        return 2

    if args.c3_font_sizes and "Simulator smoke test passed: bitmap font sizes" not in proc.stdout:
        print("Simulator did not complete the bitmap font-size checks", file=sys.stderr)
        return 2

    if args.cpfont_heading_sizes and "Publisher cpfont headings: sizes, layout, reload, dictionary and resize passed" not in proc.stdout:
        print("Simulator did not complete the publisher cpfont heading checks", file=sys.stderr)
        return 2

    if args.reader_resilience and "Simulator smoke test passed: reader resilience" not in proc.stdout:
        print("Simulator did not complete the reader resilience checks", file=sys.stderr)
        return 2

    if args.reader_font_layout and "Simulator smoke test passed: reader font layout" not in proc.stdout:
        print("Simulator did not complete the Reader Font layout checks", file=sys.stderr)
        return 2

    if args.font_browser_return and "Simulator smoke test passed: font browser return" not in proc.stdout:
        print("Simulator did not complete the font browser return checks", file=sys.stderr)
        return 2

    if args.font_cache_identity and "Simulator smoke test passed: font cache identity" not in proc.stdout:
        print("Simulator did not complete font cache identity checks", file=sys.stderr)
        return 2

    if args.font_family and not args.c3_font_sizes and not args.reader_font_layout and not args.font_browser_return and not args.font_cache_identity:
        tab_change = proc.stdout.find("Reader Menu tab changed after TTF Native selection")
        reader_return = proc.stdout.find("Reader restored after TTF Native selection", tab_change)
        if tab_change < 0 or reader_return < 0 or "Loading file:" not in proc.stdout[tab_change:reader_return]:
            print("Reader did not reload its page after changing TTF options and switching tabs", file=sys.stderr)
            return 2

    return 0


# Touch profiles: the EEGO A4, the device OrbitInk targets.
TOUCH_ENVS = ("eego-a4-simulator", "metalio-4plus-simulator")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--touch-availability", action="store_true", help="Check Home redraws after delayed touch startup and hardware loss")
    parser.add_argument("--sleep-screen-colors", action="store_true", help="Check retained sleep screen colors, Dark Mode preference and default fallback")
    parser.add_argument("--sleep-screen-captures", help="Directory for Page Overlay display-color captures (PGM)")
    parser.add_argument("--custom-sleep-images", action="store_true", help="Check custom BMP Fit/Crop, orientation, cached redraws and packed PNG overlays; captures via --about-captures")
    parser.add_argument("--dictionary-hints", action="store_true", help="Check dictionary hints preserve surrounding book pixels and clear old labels")
    parser.add_argument("--reader-status-bars", metavar="DIR",
                        help="Capture the EPUB reader's status bars over a settings matrix into DIR (T-BAR)")
    parser.add_argument("--reader-opening", metavar="DIR",
                        help="Open chapters cold, cached, deep, full-section and cancelled; write the states and captures into DIR (T-OPEN)")
    parser.add_argument("--reader-anchors", metavar="DIR",
                        help="Jump to paragraph and <span> ids of another chapter, cold, half built and prefetched; write the pages and captures into DIR (T-ANCHOR)")
    parser.add_argument("--reader-prerender", metavar="DIR",
                        help="Turn pages shown from the page prerendered during the previous refresh and compare them with ordinary repaints; write the results into DIR (T-PRE)")
    parser.add_argument("--reader-resilience", metavar="DIR",
                        help="Check that the reading place survives font, rotation, link and reopening, and that a card error is not the end of the book; write the fixture into DIR (T-KEEP)")
    parser.add_argument("--reader-positions", metavar="DIR",
                        help="Mint BookOrbit positions for bookmarks and highlights; write them and page captures into DIR (T-POS)")
    parser.add_argument("--unicode-spaces", action="store_true", help="Check native Unicode spacing metrics and blank normal, rotated and scaled rendering")
    parser.add_argument("--factory-flash", action="store_true",
                        help="Use the reported 80 KiB factory partition; verify it remains unchanged (S3 profiles)")
    parser.add_argument("--book", default=str(DEFAULT_BOOK), help="EPUB fixture to copy into the isolated simulator fs_")
    parser.add_argument("--env", choices=("eego-a4-simulator", "metalio-4plus-simulator"), default="eego-a4-simulator",
                        help="PlatformIO simulator environment to build and run")
    parser.add_argument("--status-bar-lifecycle", action="store_true", help="Exercise reader settings return and reflow")
    parser.add_argument("--wifi-transmit-power", action="store_true", help="Check Wi-Fi power defaults, device picker and persistence")
    parser.add_argument("--image-display", action="store_true", help="Check combined image choices and saved preference compatibility")
    parser.add_argument("--tilt-settings", action="store_true", help="Check tilt preference visibility, device editing and persistence")
    parser.add_argument("--chapter-percentage", action="store_true", help="Check chapter percentage slot selection, removal, reload and rendered formats")
    parser.add_argument("--centered-status-bar", action="store_true", help="Check Center Status Bar and Separator rows, popups and persistence")
    parser.add_argument("--status-bar-feature", action="store_true", help="Check status bar visibility, independent sizes, disk reload and rendered theme/orientation matrix")
    parser.add_argument("--theme-calibration", action="store_true", help="Check Minimal/Dashboard home and sleep artwork against calibrated bounds")
    parser.add_argument("--series-search", action="store_true", help="Check that a Library search (all books and Recently opened) finds books by their series name")
    parser.add_argument("--list-focus", action="store_true", help="Check the option picker, OPDS servers and Settings Backups lists opened by touch: no focus ring, first button only shows it, a suppressed Confirm picks nothing")
    parser.add_argument("--wifi-list-focus", action="store_true", help="Check the Wi-Fi networks list opened by touch: no focus ring, saved/secured status in words, first button only shows the ring, a touch hides it")
    parser.add_argument("--pagination-fingerprint", help="Write a layout and pixel hash of every page of --book (built-in families, 2 sizes, 2 orientations) to this TSV; compare two with scripts/pagination_fingerprint.py compare")
    parser.add_argument("--time-zone", action="store_true", help="Check time zones: beta.2 offset migrated to Central Europe, summer-time changes, read-only offset row, past instants")
    parser.add_argument("--detailed-trace", action="store_true", help="Check the Diagnostics detailed trace: input, screen and frame lines, no private text, file rotation, automatic switch-off")
    parser.add_argument("--time-picker", action="store_true", help="Check the frontlight time picker under OrbitInk: 24-hour and 12-hour keypad entry, AM/PM field, OK result")
    parser.add_argument("--screen-calibration", action="store_true", help="Check screen calibration button/touch editing, save, cancel, reset and rotations")
    parser.add_argument("--receive-folder", action="store_true", help="Check receive folder selection, navigation and cancellation")
    parser.add_argument("--file-selection", action="store_true", help="Check file browser multi-select: move a folder of books with their reading data, delete after confirmation")
    parser.add_argument("--receive-folder-captures", help="Directory for receive folder picker framebuffer captures (PGM)")
    parser.add_argument("--status-bar-captures", help="Directory for status bar feature framebuffer captures (PGM)")
    parser.add_argument("--asset-downloads", action="store_true", help="Check mocked online catalog/download/explicit activation across minimal-boot reboots (requires test-only .invalid compiled endpoint)")
    parser.add_argument("--asset-snapshot", help="Producer snapshot directory or snapshot.json copied read-only into disposable HTTP fixtures")
    parser.add_argument("--asset-empty-catalog", action="store_true", help="Verify a valid empty catalog exits without a transfer or network-error retry")
    parser.add_argument("--asset-captures", help="Directory for asset-download framebuffer captures (PGM)")
    parser.add_argument("--hyphenation", action="store_true", help="Check SD pack management, pinned flash banks, restart activation and deletion")
    parser.add_argument("--hyphenation-captures", help="Directory for hyphenation manager framebuffer captures (PGM)")
    parser.add_argument("--clipping-selection", action="store_true", help="Check floating text actions, selection handles, dismissal and saving")
    parser.add_argument("--dictionary", action="store_true", help="Check French contractions and exact dictionary matches")
    parser.add_argument("--dictionary-dictzip", action="store_true", help="Use dictzip fixtures with dictionary lookup/paging checks")
    parser.add_argument("--dictionary-paging", action="store_true", help="Check power-button dictionary page turns")
    parser.add_argument("--gesture-shortcuts", action="store_true", help="Check page gesture and front-button shortcut migrations, input, catalogs and UI")
    parser.add_argument("--c3-font-sizes", "--bitmap-font-sizes", dest="c3_font_sizes", action="store_true", help="Check bitmap font sizes, inline layout, page cache, selection and SD reload")
    parser.add_argument("--font-cache-identity", action="store_true", help="Check equivalent bitmap size hints preserve fonts and cached pages (requires a cpfont family with 14/17/21pt files)")
    parser.add_argument("--cpfont-heading-sizes", action="store_true", help="Check publisher heading targets with an 8-20pt cpfont family (requires --c3-font-sizes, --font-dir and --font-family)")
    parser.add_argument("--font-size-book", action="store_true", help="Also render every page of --book with C3 fonts, checking its opening drop cap")
    parser.add_argument("--font-size-initial", default="R", help="Expected drop-cap text in --font-size-book (default: R)")
    parser.add_argument("--font-dir", help="Font fixtures copied into isolated /fonts")
    parser.add_argument("--ruled-lines", action="store_true", help="Check line shades on the same EPUB or TXT page; captures via --about-captures")
    parser.add_argument("--text-darkness", action="store_true", help="Check text darkness persistence, reader menu and bitmap/TTF shading (S3); captures via --about-captures")
    parser.add_argument("--font-recovery", action="store_true", help="Check reader selection recovery after font catalog memory pressure")
    parser.add_argument("--font-browser-return", action="store_true", help="Check SD font lookup and book rendering after leaving a minimal-network font browser boot")
    parser.add_argument("--font-family", help="Exercise custom-font size and dictionary lifecycle")
    parser.add_argument("--reader-font-layout", action="store_true", help="Check Reader Font row bounds, scrolling and TTF touch navigation across orientations and UI sizes (X4 Pro; requires --font-dir and --font-family)")
    parser.add_argument("--timeout", type=int, help="Seconds before the simulator run is treated as hung (default: 120; 180 for about or support export; 300 for frontlight layout or asset downloads)")
    parser.add_argument("--page-turns", type=int, default=2, help="Number of EPUB page-forward taps to run")
    parser.add_argument("--theme", choices=sorted(THEMES), help="UI theme to use during the smoke test")
    parser.add_argument("--home-drawer-sync-return", action="store_true", help="Check that a sync from the Home drawer returns to the book across network reboots")
    parser.add_argument("--reader-top-drawer", action="store_true", help="Check capability-based reader top drawer, details/light controls, dismissal, bottom menu and Home action")
    parser.add_argument("--frontlight-sync", action="store_true", help="Check frontlight sync outside the reader with stats enabled and disabled (X4 Pro)")
    parser.add_argument("--frontlight-layout", action="store_true", help="Check frontlight drawer bounds, handle swipes/taps, reader return and explicit Home across scales, orientations and themes (X4 Pro)")
    parser.add_argument("--frontlight-captures", help="Directory for frontlight layout framebuffer captures (PGM)")
    parser.add_argument("--redraw-touches", action="store_true",
                        help="Check that every screen wired to RedrawTouchQueue keeps and replays a tap made during a redraw")
    parser.add_argument("--opds-catalog", action="store_true", help="Check OPDS catalog release and download return flows")
    parser.add_argument("--support-export", action="store_true", help="Check support export privacy, scopes, cancellation and failure preservation")
    parser.add_argument("--bookmarks", action="store_true", help="Check long bookmark lists from Home and the reader, scrolling, deletion and jumps; captures via --about-captures")
    parser.add_argument("--clipping-metadata", action="store_true", help="Check finished-book metadata migration, blank saved-book recovery and filename fallback; captures via --about-captures")
    parser.add_argument("--about", action="store_true", help="Check About navigation, paging and read-only snapshots across scales/orientations")
    parser.add_argument("--release-notes", action="store_true", help="Check the one-time What's New screen (OK dismisses it once, landscape hints) and the Settings Release Notes entry; captures via --about-captures")
    parser.add_argument("--about-captures", help="Directory for About framebuffer captures (PGM)")
    parser.add_argument("--settings-back", action="store_true", help="Check consistent back headers, tap targets and navigation across screens, themes, orientations and sizes (touch profiles)")
    parser.add_argument("--interval-layout", action="store_true", help="Check interval picker spacing and touch targets in all rotations and UI scales; captures via --about-captures")
    parser.add_argument("--menu-orientation", action="store_true", help="Check physical menu labels/actions in all rotations independently of reader preferences; captures via --about-captures")
    parser.add_argument("--home-swipe", action="store_true", help="Check bottom-edge Home swipes, ordinary list swipes, and reader menu gestures on touch devices")
    parser.add_argument("--home-themes", action="store_true", help="Compare drawer theme changes with fresh Home renders (X4 Pro)")
    parser.add_argument("--no-build", dest="build", action="store_false", help="Run the existing simulator binary")
    parser.add_argument("--window", dest="headless", action="store_false", help="Show the SDL window instead of using dummy video")
    parser.set_defaults(build=True, headless=True)
    args = parser.parse_args()
    if args.touch_availability and args.env not in TOUCH_ENVS:
        parser.error("--touch-availability requires a touch simulator")
    if args.settings_back and args.env not in TOUCH_ENVS:
        parser.error("--settings-back requires a touch simulator profile")
    if args.font_browser_return and (not args.font_dir or not args.font_family):
        parser.error("--font-browser-return requires --font-dir and --font-family")
    if args.reader_font_layout and (args.env not in TOUCH_ENVS or not args.font_dir or not args.font_family):
        parser.error("--reader-font-layout requires a touch --env (eego-a4-simulator), --font-dir and --font-family")
    if (args.asset_snapshot or args.asset_captures or args.asset_empty_catalog) and not args.asset_downloads:
        parser.error("asset fixture/capture options require --asset-downloads")
    if args.asset_downloads and args.hyphenation:
        parser.error("--asset-downloads and --hyphenation are separate smoke scenarios")
    if args.c3_font_sizes and not (args.font_dir and args.font_family):
        parser.error("--bitmap-font-sizes requires --font-dir and --font-family with cpfont fixtures")
    if args.cpfont_heading_sizes and not (args.c3_font_sizes and args.font_dir and args.font_family):
        parser.error("--cpfont-heading-sizes requires --c3-font-sizes, --font-dir and --font-family")
    if args.font_cache_identity and not (args.font_dir and args.font_family):
        parser.error("--font-cache-identity requires --font-dir and --font-family with 14/17/21pt cpfonts")
    if args.font_size_book and not args.c3_font_sizes:
        parser.error("--font-size-book requires --c3-font-sizes")
    return args


def packed_sleep_pngs() -> dict[str, bytes]:
    """160x160 PNGs of 1, 2 and 4 bits a pixel, one sample value per half."""
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    def png(depth: int, color: int, left: int, right: int, extra: bytes = b"") -> bytes:
        def half(sample: int) -> bytes:
            byte = 0
            for _ in range(8 // depth):
                byte = byte << depth | sample
            return bytes([byte]) * (80 * depth // 8)

        rows = (b"\0" + half(left) + half(right)) * 160
        header = struct.pack(">IIBBBBB", 160, 160, depth, color, 0, 0, 0)
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + extra + chunk(b"IDAT", zlib.compress(rows)) +
                chunk(b"IEND", b""))

    # Entry 3 is black, 5 is white, the unused ones a middle gray.
    palette = b"".join(bytes([{3: 0, 5: 255}.get(entry, 128)]) * 3 for entry in range(16))
    return {
        "gray1": png(1, 0, 0, 1),
        "gray2": png(2, 0, 0, 3),
        "palette4": png(4, 3, 3, 5, chunk(b"PLTE", palette)),
        "transparent2": png(2, 0, 0, 1, chunk(b"tRNS", struct.pack(">H", 0))),
    }


def main() -> int:
    return run_smoke(parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
