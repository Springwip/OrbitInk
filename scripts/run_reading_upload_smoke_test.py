#!/usr/bin/env python3
"""Exercise confirmed recursive uploads against an isolated local server and SD fixture."""
import argparse
import base64
import hashlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading

ROOT = Path(__file__).resolve().parents[1]

# Logged by the simulator after accepting a kept position: the page shown and its words.
KEPT_SHOWN = re.compile(r'Kept position shown on spine (\d+) page (\d+) of')
KEPT_WORDS = re.compile(r'Kept page words: (.*)$', re.MULTILINE)  # in pieces of 120 bytes
KEPT_XPOINTER = re.compile(r'^/body/DocFragment\[(\d+)\]/body/p\[(\d+)\]/text\(\)\[1\]\.(\d+)$')


def squeeze(text):
    """Text without spaces or hyphens, so line breaks and hyphenation do not matter."""
    return re.sub(r'[\s\u00ad\-]', '', text)


def kept_text(book, xpointer):
    """The text an XPointer of the fixture points at, read from the EPUB by this script
    (UPL-M-r: an oracle that does not go through the firmware's ProgressMapper)."""
    import xml.etree.ElementTree as ET
    import zipfile
    match = KEPT_XPOINTER.match(xpointer)
    assert match, f'unexpected kept XPointer shape: {xpointer}'
    spine, paragraph, offset = (int(v) for v in match.groups())
    with zipfile.ZipFile(book) as epub:
        container = ET.fromstring(epub.read('META-INF/container.xml'))
        opf_path = next(e.get('full-path') for e in container.iter() if e.tag.endswith('rootfile'))
        opf = ET.fromstring(epub.read(opf_path))
        items = {e.get('id'): e.get('href') for e in opf.iter() if e.tag.endswith('}item')}
        refs = [e.get('idref') for e in opf.iter() if e.tag.endswith('}itemref')]
        chapter = ET.fromstring(epub.read(str(Path(opf_path).parent / items[refs[spine - 1]])))
    body = next(e for e in chapter if e.tag.endswith('}body'))
    paragraphs = [e for e in body if e.tag.endswith('}p')]
    return spine - 1, paragraphs[paragraph - 1].text[offset:]


def assert_page_holds(words, text):
    """The kept text starts on the page: its next 24 letters are on it, or the page ends
    with at least their first 8 (the rest is on the next page)."""
    page = squeeze(words)
    phrase = squeeze(text)[:24]
    assert len(phrase) == 24, text
    held = phrase in page or any(page.endswith(phrase[:n]) for n in range(8, 24))
    assert held, f'kept text {phrase!r} is not on the page shown: {page[:400]!r}'


def write_recompressed_copy(source, target, level):
    """Writes source's EPUB entries again at another compression level: the same book
    content under a different content hash (KOReader partial MD5)."""
    import zipfile
    with zipfile.ZipFile(source) as zin, zipfile.ZipFile(target, 'w') as zout:
        for info in zin.infolist():
            data = zin.read(info.filename)
            if info.compress_type == zipfile.ZIP_STORED:
                zout.writestr(info, data)
            else:
                zout.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=level)
    assert source.read_bytes() != target.read_bytes()


def read_sync_ids(fs):
    """Parses /.orbitink/sync_ids.bin (docs/file-formats.md), checking every CRC."""
    import zlib
    data = (fs / '.orbitink/sync_ids.bin').read_bytes()
    assert data[0] == 1, 'sync_ids version'
    assert int.from_bytes(data[6:10], 'little') == zlib.crc32(data[:6]), 'sync_ids header crc'
    out, offset = {}, 10
    while offset < len(data):
        entry_id, length = data[offset:offset + 16], data[offset + 16]
        path = data[offset + 17:offset + 17 + length]
        crc = int.from_bytes(data[offset + 17 + length:offset + 21 + length], 'little')
        assert crc == zlib.crc32(data[offset:offset + 17 + length]), ('sync_ids entry crc', path)
        out[path.decode()] = entry_id.hex()
        offset += 21 + length
    return out


def read_sync_pending(fs):
    """sync_pending.bin: version byte, entries of (mask, u16 path length, path), CRC32."""
    path = fs / '.orbitink/sync_pending.bin'
    data = path.read_bytes()[1:-4] if path.exists() else b''
    entries, offset = {}, 0
    while offset < len(data):
        mask, length = data[offset], int.from_bytes(data[offset + 1:offset + 3], 'little')
        entries[data[offset + 3:offset + 3 + length].decode()] = mask
        offset += 3 + length
    return entries


def read_stats_caught_up(fs):
    """sync_state.bin: version, u16+url, u16+username, flags (bit 0 = stats catch-up done)."""
    path = fs / '.orbitink/sync_state.bin'
    if not path.exists():
        return False  # no state saved yet: every catch-up is still to do
    data = path.read_bytes()
    offset = 1
    for _ in range(2):
        offset += 2 + int.from_bytes(data[offset:offset + 2], 'little')
    return bool(data[offset] & 0x01)


def walked_book_order(log):
    """Document ids of first.epub and second.EPUB in the order the sync walked them.

    Read from the device's own log of the walk (one progress lookup per book),
    never from what the test server received. The walk follows the listing of
    /read, where first.epub and the sub/ folder (holding second.EPUB) sit side by
    side; the simulator's FAT slot table sets that order and
    CROSSINK_SIM_DIR_ORDER changes it.
    """
    first = hashlib.md5(b'first.epub').hexdigest()
    second = hashlib.md5(b'second.EPUB').hexdigest()
    walked = []
    for doc in re.findall(r'\[KOSync\] Getting progress: \S*/syncs/progress/([0-9a-f]{32})', log):
        if doc in (first, second) and doc not in walked:
            walked.append(doc)
    assert len(walked) == 2, ('walk order not in the log', walked)
    return walked


def check_walk(mode, walked, log):
    """The walk must follow the simulator's own slot trace for /read, in this run.

    first.epub and the sub/ folder (second.EPUB) are first listed together, so the
    slot table orders them by name; CROSSINK_SIM_DIR_ORDER=reverse gives the exact
    mirror. The walk is also kept for --check-walk-log, which compares the runs.
    """
    entry_doc = {'first.epub': hashlib.md5(b'first.epub').hexdigest(),
                 'sub': hashlib.md5(b'second.EPUB').hexdigest()}
    seen, slot = [], {}
    for line in log.splitlines():
        found = re.match(r'\[SIMDIR\] new \S*/fs_/read/(first\.epub|sub)$', line.strip())
        if found:
            seen.append(found[1])
        found = re.match(r'\[SIMDIR\] slot \S*/fs_/read/(first\.epub|sub) = (\d+)$', line.strip())
        if found:
            slot[found[1]] = int(found[2])
    assert sorted(seen) == sorted(slot) == sorted(entry_doc), ('no slot trace for /read', seen, slot)
    by_slot = sorted(slot, key=slot.get)
    assert walked == [entry_doc[name] for name in by_slot], ('walk does not follow the slots', walked, slot)
    order = os.environ.get('CROSSINK_SIM_DIR_ORDER', '') or 'default'
    if order in ('default', 'reverse'):
        expected = sorted(entry_doc, reverse=order == 'reverse')
        assert by_slot == expected, ('slots ignore the listing order', order, slot)
    print(f'walk {mode} [{order}]: ' + ', '.join(by_slot))
    path = os.environ.get('ORBITINK_SMOKE_WALK_LOG')
    if path:
        with open(path, 'a') as out:
            out.write(json.dumps({'order': order, 'mode': mode, 'walk': walked}) + '\n')


def check_walk_log(path):
    """The reversed listing must walk the books in the opposite order, mode by mode."""
    walks = {}
    for line in Path(path).read_text().splitlines():
        entry = json.loads(line)
        walks.setdefault(entry['mode'], {})[entry['order']] = entry['walk']
    checked = 0
    for mode, by_order in sorted(walks.items()):
        if 'default' in by_order and 'reverse' in by_order:
            assert by_order['reverse'] == by_order['default'][::-1], (mode, by_order)
            checked += 1
    assert checked, ('no mode ran in both default and reverse order', walks)
    print(f'PASS: reverse listing walked the opposite order in {checked} modes')


def read_progress_snapshot(fs, name='progress-result.json'):
    """Reads the logical position selected by EpubReaderUtils in the simulator."""
    return json.loads((fs / name).read_text())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--program', type=Path, default=ROOT / '.pio/build/eego-a4-simulator/program')
    parser.add_argument('--mode', action='append', help='Run only the named scenarios (repeatable)')
    parser.add_argument('--touch', action='store_true', help='Include the touch Back check (requires a touch simulator)')
    parser.add_argument('--check-walk-log', type=Path,
                        help='Only check a ORBITINK_SMOKE_WALK_LOG file: reverse runs walked the opposite order')
    args = parser.parse_args()
    if args.check_walk_log:
        check_walk_log(args.check_walk_log)
        return
    a4 = 'eego-a4-simulator' in args.program.resolve().as_posix()
    requests = []
    second = []  # requests after the harness starts a second sync
    gets = []
    snapshot = {}
    probes = []
    mode = 'ok'
    failed_document = None

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def do_GET(self):
            reply = {}
            if self.path.split('?', 1)[0] == '/api/v1/stats/streak':
                reply = {'v': 1, 'anchor_day': 9769, 'streak': 0,
                         'history_b64': base64.b64encode(bytes(92)).decode()}
            (second if (fs / 'second-sync-started').exists() else gets).append(('GET', self.path))
            if self.path.startswith('/api/v1/clippings/'):
                from urllib.parse import parse_qs, urlparse
                url = urlparse(self.path)
                document = url.path.rsplit('/', 1)[-1]
                query = parse_qs(url.query)
                cursor = int(query['cursor'][0])
                items = []
                if mode in ('clippings-download', 'folder-download') and document == hashlib.md5(b'unread.epub').hexdigest() and cursor == 0:
                    items = [{'id': 'other-reader-highlight', 'revision': 1, 'deleted': 0,
                              'spine': 0, 'start_page': 0, 'end_page': 0, 'pages': 1,
                              'start_word': 0, 'end_word': 3, 'words': 4, 'para': None,
                              'chapter': 'Chapter', 'text': 'Selection from another reader',
                              'created_at': 1790000000, 'layout_signature': 123}]
                data = json.dumps({'document': document, 'sync_version': 2,
                                   'cursor': 1 if items else cursor, 'more': False, 'items': items}).encode()
                self.send_response(200)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return
            if self.path.startswith('/api/v1/progress/changes') and mode.startswith('feed-'):
                from urllib.parse import parse_qs, urlparse
                query = parse_qs(urlparse(self.path).query)
                assert query['device'] == ['crossink-simulator'], self.path
                since = int(query['since'][0])
                status, reply = 200, {'changes': [], 'cursor': 5 if since == 0 else since, 'more': False}
                if mode == 'feed-404':
                    status, reply = 404, {}
                elif since == 5:
                    snapshot['first'] = read_progress_snapshot(fs, 'progress-before-pull.json')
                    # first.epub moved ahead on another reader, plus a book this
                    # reader does not have (parked for when it is opened).
                    remote = json.loads((fs / 'remote-progress.json').read_text())
                    remote['document'] = read_sync_ids(fs)['/read/first.epub']
                    remote['aliases'] = []
                    unknown = dict(remote, document='ab' * 16, device='Phone')
                    reply = {'changes': [remote, unknown], 'cursor': 7, 'more': False}
                data = json.dumps(reply).encode()
                self.send_response(status)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return
            if self.path == '/api/v1/stats/summary':
                probes.append(self.path)
                # Only Authenticate probes; a sync must never ask.
                status = 200
                # A catch-all proxy page must not count as the stats API.
                data = json.dumps({'devices': []}).encode()
                self.send_response(status)
                self.send_header('Content-Type', 'application/json')
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return
            if mode in ('current-equal', 'current-ask-equal', 'current-download', 'current-menu-cold', 'current-menu-cold-cancel', 'current-menu-cold-percent', 'current-menu-cold-uncached', 'folder-mixed', 'folder-equal', 'folder-ask', 'folder-ask-cancel', 'folder-ask-skip', 'folder-ask-skip-landscape', 'folder-ask-exit-held', 'folder-local-ahead'):
                expected = json.loads((fs / 'expected-progress.json').read_text())
                if mode.startswith('current-menu-cold'):
                    expected['document'] = hashlib.md5(b'unread.epub').hexdigest()
                    if mode == 'current-menu-cold-percent':
                        expected['progress'] = ''
                        expected['percentage'] = 0.4
                if self.path.split('?', 1)[0].endswith(expected['document']):
                    reply = expected
                    if mode == 'folder-local-ahead':
                        reply['percentage'] *= 0.1
                    if mode in ('current-download', 'folder-mixed', 'folder-ask', 'folder-ask-cancel', 'folder-ask-skip',
                                'folder-ask-skip-landscape', 'folder-ask-exit-held'):
                        reply = json.loads((fs / 'remote-progress.json').read_text())
            data = json.dumps(reply).encode()
            self.send_response(200)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_PUT(self):
            nonlocal failed_document
            body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
            assert self.headers['x-auth-user'] == 'smoke'
            assert self.headers['x-auth-key'] == hashlib.md5(b'smoke-password').hexdigest()
            (second if (fs / 'second-sync-started').exists() else requests).append((self.path, body))
            status = 200
            reply = {'until': 1, 'accepted': 1, 'timestamp': 1, 'counter_ids': 1, 'accepted_daily': 1, 'document': body.get('document', '')}
            if self.path == '/api/v1/stats/sessions':
                reply['accepted_session_ids'] = [item['session_id'] for item in body['items']]
            if self.path == '/api/v1/stats/counters/books':
                reply['accepted'] = len(body['items'])
            if mode == 'auth':
                status = 401
            if mode == 'unsupported' and self.path.startswith('/api/v1/'):
                status = 404
            if mode.startswith('counter-unsupported') and self.path.startswith('/api/v1/stats/counters/'):
                status = 404
            if mode == 'folder-global-failure' and self.path == '/api/v1/stats/counters/global':
                status = 500
            if mode == 'feed-batch-404' and self.path == '/api/v1/progress/batch':
                status = 404  # a server with the change feed but no batch route
            if mode == 'feed-batch-500' and self.path == '/api/v1/progress/batch':
                status = 500
            failure_endpoint = ('/api/v1/stats/counters/books' if mode == 'folder-skip-stats' else
                                '/api/v1/clippings/' if mode == 'folder-skip-clippings' else '/syncs/progress')
            if mode.startswith('folder-skip-') and 'invalid' not in mode and self.path.startswith(failure_endpoint):
                document = body.get('document') or (body.get('items') or [{}])[0].get('document') or self.path.rsplit('/', 1)[-1]
                if failed_document is None:
                    failed_document = document
                if document == failed_document or mode == 'folder-skip-all':
                    status = 500
            data = json.dumps(reply).encode()
            self.send_response(status)
            self.send_header('Content-Type', 'application/json')
            self.send_header('Content-Length', str(len(data)))
            self.end_headers()
            self.wfile.write(data)

    server = ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        modes = ['clippings-download', 'folder-download', 'ok', 'all-books', 'stats-entry', 'stats-twice', 'clippings-only', 'clippings-twice', 'disabled', 'cancel', 'auth', 'unsupported', 'counter-unsupported', 'counter-unsupported-twice', 'folder-mixed', 'folder-equal', 'folder-local-ahead', 'folder-ask', 'folder-ask-cancel', 'folder-ask-skip', 'folder-ask-skip-landscape', 'folder-ask-exit-held', 'folder-exit-held', 'folder-missing-cache', 'folder-skip-progress', 'folder-skip-stats', 'folder-skip-clippings', 'folder-skip-invalid', 'folder-skip-all', 'current-upload', 'current-upload-crosspoint', 'current-equal', 'current-ask-upload', 'current-ask-equal', 'current-download', 'current-menu', 'current-menu-cold', 'current-menu-cold-cancel', 'current-menu-cold-percent', 'current-menu-cold-none', 'current-menu-cold-uncached', 'folder-no-progress', 'folder-legacy-progress', 'folder-zero-count', 'folder-past-end', 'folder-empty', 'folder-global-failure', 'folder-no-stats', 'folder-tracking-disabled', 'feed-twice', 'feed-parked', 'feed-404', 'feed-batch-404', 'feed-batch-500', 'current-menu-kept', 'open-kept-accept', 'open-kept-decline', 'open-kept-behind', 'open-kept-unprepared', 'matching-confirm', 'matching-cancel', 'matching-web']
        if args.touch:
            modes += ['folder-done-touch']
        modes += ['folder-done-confirm']
        if args.mode:
            unknown = set(args.mode) - set(modes)
            if unknown:
                parser.error(f"Unknown scenarios: {', '.join(sorted(unknown))}")
            modes = args.mode
        for mode in modes:
            requests.clear()
            second.clear()
            gets.clear()
            probes.clear()
            failed_document = None
            with tempfile.TemporaryDirectory(prefix='orbitink-reading-upload-') as directory:
                fs = Path(directory) / 'fs_'
                for folder in ('read/sub', 'read/.hidden', 'read-sibling'):
                    (fs / folder).mkdir(parents=True)
                fixture = ROOT / 'test/epubs/test_reader_rendering_matrix.epub'
                # Each path holds its own book: same text and structure (the progress and
                # clipping fixtures point into it) but other bytes, so another content hash.
                # Progress and clippings also live under the book's content hash
                # (book_<hash>/, EpubReaderUtils::loadProgress), so byte-identical copies
                # would be one book sharing one state: unread.epub would not be unread.
                shutil.copy2(fixture, fs / 'read/first.epub')
                for level, book in enumerate(('read/sub/second.EPUB', 'read/unread.epub',
                                              'read/.hidden/hidden.epub', 'read-sibling/outside.epub'), 1):
                    write_recompressed_copy(fixture, fs / book, level)
                (fs / 'read/notes.txt').write_text('Not an EPUB')
                (fs / 'My Clippings.txt').write_text('Local export stays here\n')
                env = os.environ.copy()
                # The slot trace lets each run check its walk against the simulator's listing.
                env.update(SDL_VIDEODRIVER='dummy', ORBITINK_SIMULATOR_SMOKE_TEST='1', CROSSINK_SIM_DIR_ORDER_LOG='1',
                           ORBITINK_READING_TEST_SERVER=f'http://127.0.0.1:{server.server_port}')
                for key in tuple(env):
                    if key.startswith('ORBITINK_STATS_TEST_') or key.startswith('ORBITINK_READING_TEST_') and key != 'ORBITINK_READING_TEST_SERVER':
                        del env[key]
                if mode.startswith('folder-skip-'):
                    env['ORBITINK_READING_TEST_SKIP_FAILED'] = '1'
                    if mode == 'folder-skip-clippings':
                        env['ORBITINK_READING_TEST_SKIP_CLIPPINGS'] = '1'
                    if 'invalid' in mode:
                        env['ORBITINK_READING_TEST_INVALID_BOOK'] = '1'
                    if mode == 'folder-skip-all':
                        env['ORBITINK_READING_TEST_ALL_FAIL'] = '1'
                if mode in ('all-books', 'stats-entry', 'stats-twice'):
                    # A leftover XTC book with saved stats: XTC is no longer supported, so it is ignored.
                    env['ORBITINK_READING_TEST_XTC'] = '1'
                if mode in ('stats-entry', 'stats-twice'):
                    env['ORBITINK_READING_TEST_STATS_ENTRY'] = '1'
                if mode in ('stats-twice', 'clippings-twice', 'feed-twice', 'feed-parked', 'feed-batch-404', 'feed-batch-500',
                            'counter-unsupported-twice'):
                    env['ORBITINK_READING_TEST_TWICE'] = '1'
                if mode.startswith('feed-'):
                    env['ORBITINK_READING_TEST_FEED'] = '1'
                if mode == 'feed-parked':
                    env['ORBITINK_READING_TEST_PARKED'] = '1'
                if mode == 'stats-twice':
                    env['ORBITINK_READING_TEST_MARK_PENDING'] = '/read/first.epub'
                if mode in ('clippings-only', 'clippings-twice', 'clippings-download'):
                    env['ORBITINK_READING_TEST_CLIPPINGS_ONLY'] = '1'
                if mode in ('all-books', 'stats-entry', 'stats-twice'):
                    env['ORBITINK_READING_TEST_ALL'] = '1'
                if mode in ('disabled', 'cancel'):
                    env['ORBITINK_READING_TEST_' + mode.upper()] = '1'
                if mode == 'folder-done-touch':
                    env['ORBITINK_READING_TEST_DONE_TOUCH'] = '1'
                if mode == 'folder-done-confirm':
                    env['ORBITINK_READING_TEST_DONE_CONFIRM'] = '1'
                if mode.startswith('folder-ask') or mode.startswith('current-ask'):
                    env['ORBITINK_READING_TEST_ASK'] = '1'
                if mode == 'folder-ask-cancel':
                    env['ORBITINK_READING_TEST_ASK_CANCEL'] = '1'
                if mode.startswith('folder-ask-skip'):
                    env['ORBITINK_READING_TEST_ASK_SKIP'] = '1'
                if mode.endswith('-landscape'):
                    env['ORBITINK_READING_TEST_LANDSCAPE'] = '1'
                if mode == 'folder-ask-exit-held':
                    env['ORBITINK_READING_TEST_ASK_EXIT_HELD'] = '1'
                if mode == 'folder-exit-held':
                    env['ORBITINK_READING_TEST_EXIT_HELD'] = '1'
                variants = {'folder-no-progress': 'missing', 'folder-legacy-progress': 'legacy4',
                            'folder-zero-count': 'zero', 'folder-past-end': 'past-end'}
                if mode in variants:
                    env['ORBITINK_READING_TEST_PROGRESS_VARIANT'] = variants[mode]
                if mode == 'folder-empty':
                    env['ORBITINK_READING_TEST_EMPTY_FOLDER'] = '1'
                if mode == 'folder-no-stats':
                    env['ORBITINK_READING_TEST_NO_STATS'] = '1'
                if mode == 'folder-tracking-disabled':
                    env['ORBITINK_READING_TEST_TRACKING_DISABLED'] = '1'
                if mode == 'folder-missing-cache':
                    env['ORBITINK_READING_TEST_MISSING_CACHE'] = '1'
                if mode == 'auth':
                    env['ORBITINK_READING_TEST_ERROR'] = '1'
                if mode.startswith('current-'):
                    env['ORBITINK_READING_TEST_CURRENT'] = '1'
                if mode == 'current-upload-crosspoint':
                    env['ORBITINK_READING_TEST_SUPPORTED'] = '1'
                if mode.startswith('current-menu'):
                    env['ORBITINK_READING_TEST_MENU'] = '1'
                if mode.startswith('current-menu-cold'):
                    env['ORBITINK_READING_TEST_COLD'] = '1'
                if mode == 'current-menu-cold-cancel':
                    env['ORBITINK_READING_TEST_RECOVERY_CANCEL'] = '1'
                if mode == 'current-menu-cold-percent':
                    env['ORBITINK_READING_TEST_PERCENT_ONLY'] = '1'
                if mode == 'current-menu-cold-uncached':
                    # Home drawer Sync Book on a book with no cache (never opened, or after
                    # Clear cache): the sync must build it before Wi-Fi.
                    env['ORBITINK_READING_TEST_UNCACHED'] = '1'
                if mode == 'current-menu-cold-none':
                    # The server holds nothing for the never-opened book: nothing to settle.
                    env['ORBITINK_READING_TEST_NO_REMOTE'] = '1'
                if mode == 'current-menu-kept':
                    env['ORBITINK_READING_TEST_MENU_KEPT'] = '1'
                if mode.startswith('matching-'):
                    env['ORBITINK_READING_TEST_MATCHING'] = mode.removeprefix('matching-')
                if mode.startswith('open-kept-'):
                    env['ORBITINK_READING_TEST_OPEN_KEPT'] = mode.removeprefix('open-kept-')
                if mode.startswith('open-kept-') or mode in (
                        'folder-mixed', 'folder-equal', 'folder-ask', 'folder-ask-cancel', 'folder-ask-skip',
                        'folder-ask-skip-landscape', 'folder-ask-exit-held', 'feed-twice', 'feed-parked',
                        'feed-batch-404', 'feed-batch-500'):
                    env['ORBITINK_READING_TEST_PROGRESS_SNAPSHOT'] = '1'
                (fs / '.orbitink').mkdir(exist_ok=True)
                (fs / '.orbitink/wifi.json').write_text(json.dumps({'lastConnectedSsid':'reading-smoke','credentials':[{'ssid':'reading-smoke','password':''}]}))
                env['CROSSPOINT_SIM_WIFI_NETWORKS'] = 'reading-smoke:-40:open'
                result = subprocess.run([str(args.program.resolve())], cwd=directory, env=env,
                                        capture_output=True, text=True, timeout=120)
                log = result.stdout + result.stderr
                if result.returncode or 'Stats upload transport smoke passed' not in log:
                    print(log[-12000:])
                    raise RuntimeError(f'{mode}: simulator failed ({result.returncode})')
                if mode in ('folder-mixed', 'folder-ask', 'folder-equal', 'folder-ask-cancel', 'folder-ask-skip',
                            'folder-ask-skip-landscape', 'folder-ask-exit-held'):
                    saved = read_progress_snapshot(fs)
                    assert saved is not None, (mode, 'no readable progress slot')
                    if mode in ('folder-mixed', 'folder-ask'):
                        assert (saved['spine'], saved['page'], saved['pages']) == (0, 7, 10), (mode, saved)
                    else:
                        assert saved['spine'] == 0 and saved['page'] == 2, (mode, saved)
                progress = [body for path, body in requests if path == '/syncs/progress']
                stats = [body for path, body in requests if path == '/api/v1/stats/counters/books']
                clippings = [(path, body) for path, body in requests if path.startswith('/api/v1/clippings/')]
                globals_sent = [body for path, body in requests if path == '/api/v1/stats/counters/global']
                assert mode == 'auth' or not probes, (mode, probes)
                if mode in ('clippings-download', 'folder-download'):
                    files = list((fs / '.orbitink/clippings').glob('*.bin'))
                    imported = [f.read_bytes() for f in files if b'/read/unread.epub' in f.read_bytes()]
                    assert len(imported) == 1 and b'other-reader-highlight' in imported[0], files
                    assert b'Selection from another reader' in imported[0]
                    assert (fs / 'My Clippings.txt').read_text() == 'Local export stays here\n'
                    if mode == 'clippings-download':
                        assert not progress
                    else:
                        assert len(progress) == 2
                    assert 'clippingsFailed=0' in log, log[-10000:]
                elif mode in variants:
                    assert not progress and len(stats) == 2 and len(clippings) == 1 and len(globals_sent) == 1, requests
                    assert 'Finished: synced=0 skipped=3 failed=0' in log, log[-10000:]
                    assert 'Extras: global=0 stats=2 statsFailed=0 clippings=1 clippingsFailed=0' in log
                elif mode == 'folder-empty':
                    assert not progress and not stats and not clippings and len(globals_sent) == 1, requests
                elif mode == 'folder-no-stats':
                    # Reset-safe stats removal keeps a zeroed snapshot with a new
                    # counter ID, so the books remain syncable after local resets.
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    items = [item for body in stats for item in body['items']]
                    assert len(progress) == 2 and len(stats) == 2 and not globals_sent and len(clippings) == 1, requests
                    assert {item['document'] for item in items} == expected and len(items) == 2, stats
                    assert all(item['sessions'] == 0 and item['seconds'] == 0 and item['pages'] == 0 and
                               len(item['counter_id']) == 32 and item['counter_id'] != '0' * 32 for item in items), items
                    assert 'Extras: global=0 stats=2 statsFailed=0 clippings=1 clippingsFailed=0' in log
                elif mode == 'folder-tracking-disabled':
                    assert len(progress) == 2 and not stats and not globals_sent and len(clippings) == 1, requests
                    assert 'Extras: global=7 stats=0 statsFailed=0 clippings=1 clippingsFailed=0' in log
                elif mode == 'folder-global-failure':
                    assert len(progress) == 2 and len(stats) == 2 and len(clippings) == 1 and len(globals_sent) == 1, requests
                    assert 'Finished: synced=2 skipped=1 failed=0' in log
                    assert 'Extras: global=6 stats=2 statsFailed=0 clippings=1 clippingsFailed=0' in log
                elif mode.startswith('folder-skip-'):
                    failed = 2 if mode == 'folder-skip-all' else 1
                    progress_synced = 0 if mode == 'folder-skip-all' else 1 if ('invalid' in mode or 'progress' in mode) else 2
                    assert f'Finished: synced={progress_synced} skipped=1 failed={failed}' in log, log[-10000:]
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    assert len(globals_sent) == 1 and len(stats) == 2, requests
                    if 'invalid' in mode:
                        assert {b['document'] for b in progress} == {hashlib.md5(b'second.EPUB').hexdigest()}, requests
                    else:
                        assert {b['document'] for b in progress} == expected and len(progress) == 2, requests
                    assert len(clippings) == (2 if mode == 'folder-skip-clippings' else 1), requests
                    if mode == 'folder-skip-stats':
                        assert 'Extras: global=0 stats=1 statsFailed=1 clippings=1 clippingsFailed=0' in log
                    if mode == 'folder-skip-clippings':
                        assert 'Extras: global=0 stats=2 statsFailed=0 clippings=1 clippingsFailed=1' in log
                elif mode.startswith('current-menu-cold'):
                    assert not progress and not stats and not clippings, requests
                    confirmed = mode in ('current-menu-cold', 'current-menu-cold-uncached')
                    if mode == 'current-menu-cold-uncached':
                        assert 'Failed to load epub for progress mapping' not in log, log[-3000:]
                    if mode == 'current-menu-cold-none':
                        assert 'Nothing to sync: no position on this reader or the server' in log, log[-3000:]
                    assert len(globals_sent) == int(confirmed), requests
                    if confirmed:
                        saved = read_progress_snapshot(fs, 'unread-progress.json')
                        assert saved['hasOffset'] and saved['offset'] > 0, saved
                    else:
                        assert not (fs / 'unread-progress.json').exists()
                elif mode.startswith('current-'):
                    # Ask on conflicts asks only when positions differ: no remote position
                    # uploads silently, and an equal one finishes as Already synced. A prompt
                    # would stop before the progress PUT and the stats/clippings below.
                    assert len(progress) == (1 if mode in ('current-upload', 'current-upload-crosspoint', 'current-ask-upload',
                                                           'current-menu', 'current-menu-kept') else 0), requests
                    # A confirmed CrossPoint Sync server gets this reader's own id; others the shared one.
                    reader_id = 'crossink-simulator' if mode == 'current-upload-crosspoint' else 'crossink-device'
                    assert all(body['device_id'] == reader_id for body in progress), progress
                    assert len(stats) == 1 and len(clippings) == 1, requests
                    expected = hashlib.md5(b'first.epub').hexdigest()
                    assert all(body['document'] == expected for body in progress)
                    assert stats[0]['items'][0]['document'] == expected
                    assert clippings[0][0].endswith(expected)
                    assert sum(path == '/api/v1/stats/counters/global' for path, _ in requests) == 1
                elif mode == 'cancel':
                    assert not requests, requests
                elif mode.startswith('matching-'):
                    assert not requests and not gets, (requests, gets)
                elif mode.startswith('open-kept-'):
                    # Offering a kept position on open never touches the network. Accepting it
                    # maps the other reader's text position onto this layout: the simulator
                    # checks that the page shown holds the kept text (layout-free text offset,
                    # UPL-M-r) and logs it; the saved record must be that page. Staying keeps
                    # the saved page 2 of 10 (behind: chapter 2's start).
                    assert not requests and not gets, (requests, gets)
                    saved = read_progress_snapshot(fs)
                    assert saved is not None, (mode, 'no readable progress slot')
                    if mode == 'open-kept-accept':
                        shown = KEPT_SHOWN.findall(log)
                        words = KEPT_WORDS.findall(log)
                        assert len(shown) == 1 and words, log[-3000:]
                        remote = json.loads((fs / 'remote-progress.json').read_text())
                        spine, text = kept_text(fs / 'read/first.epub', remote['progress'])
                        assert int(shown[0][0]) == spine, (shown, remote['progress'])
                        assert_page_holds(''.join(words), text)
                        expected_position = (int(shown[0][0]), int(shown[0][1]))
                        if a4:
                            # Independent of the log: the A4 layout puts the kept text on page 2.
                            assert expected_position == (0, 1), (mode, shown)
                    else:
                        expected_position = (1, 0) if mode == 'open-kept-behind' else (0, 2)
                    assert (saved['spine'], saved['page']) == expected_position, (mode, saved)
                elif mode in ('folder-ask-cancel', 'folder-ask-exit-held'):
                    # Choices come after the run: both books' extras and second.EPUB's position
                    # (no remote one) go first. Leaving at first.epub's choice sends nothing
                    # for its position and keeps the remote one for later.
                    second_id = hashlib.md5(b'second.EPUB').hexdigest()
                    assert len(globals_sent) == 1 and len(stats) == 2 and len(clippings) == 1, requests
                    assert [b['document'] for b in progress] == [second_id], requests
                    assert 'Reviewing 1 kept conflict(s)' in log and 'Finished:' not in log, log[-10000:]
                    assert (fs / '.orbitink/sync_parked.bin').exists()
                    if mode == 'folder-ask-exit-held':
                        # Holding Exit through Upload local stops before that upload.
                        assert 'Bulk sync exited at: /read/first.epub' in log, log[-10000:]
                elif mode.startswith('folder-ask-skip'):
                    # Skip book keeps the batch going and each book's extras still send. Only the
                    # conflicting book asks; the book with no remote position uploads silently.
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    assert [b['document'] for b in progress] == [hashlib.md5(b'second.EPUB').hexdigest()], requests
                    assert len(globals_sent) == 1 and len(clippings) == 1, requests
                    assert {b['items'][0]['document'] for b in stats} == expected and len(stats) == 2, requests
                    assert 'Finished: synced=1 skipped=2 failed=0' in log, log[-10000:]
                elif mode == 'folder-exit-held':
                    # Holding Exit as a Smart sync starts leaves before any book or overall upload.
                    assert not requests, requests
                    assert 'Finished:' not in log, log[-10000:]
                elif mode == 'auth':
                    # Rejected credentials fail each book, but the run reaches every book and
                    # ends on the summary instead of stopping at the first one.
                    assert len(globals_sent) == 1 and len(progress) == 2 and len(stats) == 2 and len(clippings) == 1, requests
                    assert 'Finished: synced=0 skipped=1 failed=2' in log, log[-10000:]
                elif mode in ('stats-entry', 'stats-twice'):
                    # Sync Reading Stats: overall stats plus every book's stats in one
                    # batched request, found by walking the card. No progress or clippings.
                    # The leftover comic.xtc is not a book any more: its stats are not sent.
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    runs = 2 if mode == 'stats-twice' else 1
                    assert not progress and not clippings and len(globals_sent) == runs and len(stats) == runs, requests
                    assert {item['document'] for item in stats[0]['items']} == expected, requests
                    assert 'Extras: global=0 stats=2 statsFailed=0 clippings=0 clippingsFailed=0' in log, log[-10000:]
                    if mode == 'stats-twice':
                        # Caught up: only the book changed since the first sync.
                        assert [i['document'] for i in stats[1]['items']] == [hashlib.md5(b'first.epub').hexdigest()], requests
                elif mode in ('clippings-only', 'clippings-twice'):
                    # clippings-twice: a clipping saved after the first sync queues that book,
                    # so the second sync sends it again and nothing else.
                    # Clippings upload one request per clipping: 1 on the first sync, then
                    # both of first.epub's on the second.
                    runs = 3 if mode == 'clippings-twice' else 1
                    # On failure, show the firmware's sync log too: a duplicate upload is only
                    # explained by which flow (push, catch-up, pull) sent it.
                    sync_log = '\n'.join(line for line in log.splitlines()
                                          if any(tag in line for tag in ('StatsSync', 'ClippingsSync', 'BCID', 'SMOKE')))
                    assert not progress and not stats and not globals_sent and len(clippings) == runs, (
                        requests, sync_log[-8000:])
                    if mode == 'clippings-twice':
                        assert clippings[-1][1]['items'][0]['text'] == 'A later clipping', requests
                    assert all(path.endswith(hashlib.md5(b'first.epub').hexdigest()) for path, _ in clippings), requests
                    assert clippings[0][0].endswith(hashlib.md5(b'first.epub').hexdigest()), requests
                    assert 'Extras: global=7 stats=0 statsFailed=0 clippings=1 clippingsFailed=0' in log, log[-10000:]
                elif mode == 'all-books':
                    # The leftover comic.xtc is ignored (XTC is no longer supported); Library
                    # scope also reaches books outside /read (outside.epub has no saved progress).
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    assert len(progress) == 2 and len(globals_sent) == 1 and len(clippings) == 1, requests
                    assert {b['items'][0]['document'] for b in stats} == expected and len(stats) == 2, requests
                    # unread.epub is skipped. Sync Books walks the card, so the deleted
                    # outside.epub is simply not there.
                    skipped = 1
                    assert f'Finished: synced=2 skipped={skipped} failed=0' in log, log[-10000:]
                    assert not any(p.endswith('.xtc') for p in read_sync_ids(fs)), read_sync_ids(fs)
                    assert 'Extras: global=0 stats=2 statsFailed=0 clippings=1 clippingsFailed=0' in log, log[-10000:]
                elif mode == 'unsupported':
                    # A 404 from the clipping route marks extras unsupported, while both
                    # books' independent progress still syncs. Only first.epub has a
                    # clipping, and folder order is not fixed (a FAT card reuses freed
                    # slots): every book reached up to and including first.epub sends its
                    # stats, then the clipping 404 stops all extras.
                    first_doc = hashlib.md5(b'first.epub').hexdigest()
                    order = walked_book_order(log)
                    check_walk(mode, order, log)
                    assert len(globals_sent) == 1 and [body['document'] for body in progress] == order, requests
                    reached = order[:order.index(first_doc) + 1]
                    assert [item['document'] for body in stats for item in body['items']] == reached, requests
                    assert [path for path, _ in clippings] == [f'/api/v1/clippings/{first_doc}'], requests
                    api = [path for path, _ in requests if path.startswith('/api/v1/')]
                    assert api[-1].startswith('/api/v1/clippings/'), requests
                    assert 'Finished: synced=2 skipped=1 failed=0' in log, log[-10000:]
                    assert 'Extras: global=3 stats=0 statsFailed=0 clippings=0 clippingsFailed=0' in log, log[-10000:]
                elif mode in ('counter-unsupported', 'counter-unsupported-twice'):
                    # Missing counter routes leave capability unknown. Progress continues
                    # and the separately supported clipping route remains available.
                    # counter-unsupported-twice then runs Sync Reading Stats with the
                    # counters still missing: its requests follow the first sync's.
                    second_run = next((i for i, (path, _) in enumerate(requests)
                                       if path == '/api/v1/stats/counters/global' and i > 0), len(requests))
                    first_run = requests[:second_run]
                    stats = [body for path, body in first_run if path == '/api/v1/stats/counters/books']
                    globals_sent = [body for path, body in first_run if path == '/api/v1/stats/counters/global']
                    assert len(globals_sent) == 1 and len(progress) == 2 and len(stats) == 2 and len(clippings) == 1, requests
                    # first.epub's accepted clipping confirms the server. A counters 404 after
                    # that is a server failure (the book stays queued); one before it, while
                    # support is still unknown, is "unsupported" (also kept queued). So the
                    # failure count follows folder order, which a FAT card does not fix.
                    first_doc = hashlib.md5(b'first.epub').hexdigest()
                    order = walked_book_order(log)
                    check_walk(mode, order, log)
                    assert [item['document'] for body in stats for item in body['items']] == order, requests
                    failed_after = 1 if order[0] == first_doc else 0
                    assert f'Finished: synced=2 skipped=1 failed={failed_after}' in log, log[-10000:]
                    assert (f'Extras: global=3 stats=0 statsFailed={failed_after} clippings=1 clippingsFailed=0'
                            in log), log[-10000:]
                    # Either way no book's stats were accepted, so none may be lost: the stats
                    # catch-up stays open...
                    assert not read_stats_caught_up(fs), ('stats catch-up closed', order, log[-6000:])
                    if mode == 'counter-unsupported-twice':
                        # ...and the next sync sends each of the two books again, once.
                        assert 'Starting second sync' in log, log[-10000:]
                        again = [item['document'] for path, body in requests[second_run:]
                                 if path == '/api/v1/stats/counters/books' for item in body['items']]
                        assert sorted(again) == sorted(order), (again, requests[second_run:])
                        assert not any(path == '/syncs/progress' or path.startswith('/api/v1/clippings/')
                                       for path, _ in requests[second_run:]), requests[second_run:]
                else:
                    assert len(progress) == (1 if mode in ('folder-mixed', 'folder-equal', 'folder-ask') else 2), requests
                    assert all(0 < body['percentage'] < 1 and body['progress'] for body in progress)
                    # The overall stats upload runs first and confirms a CrossPoint Sync server, so
                    # progress then carries this reader's own id. With stats and clippings off the
                    # custom server is never confirmed and only gets the shared id.
                    reader_id = 'crossink-device' if mode == 'disabled' else 'crossink-simulator'
                    assert all(body['device_id'] == reader_id for body in progress), progress
                    # Synced EPUBs are recorded in the id map the progress pull uses.
                    ids = read_sync_ids(fs)
                    for book in progress:
                        path = next(p for p, d in ids.items() if p.endswith('/' + book['metadata']['filename']))
                        assert ids[path] == book['document'], (path, ids)
                    expected = {hashlib.md5(name.encode()).hexdigest() for name in ('first.epub', 'second.EPUB')}
                    assert {body['document'] for body in progress} == (expected - {hashlib.md5(b'first.epub').hexdigest()} if mode in ('folder-mixed', 'folder-equal', 'folder-ask') else expected)
                    if mode == 'disabled':
                        assert len(requests) == 2
                    else:
                        assert len(stats) == 2 and {b['items'][0]['document'] for b in stats} == expected
                        assert sum(path == '/api/v1/stats/counters/global' for path, _ in requests) == 1
                        assert len(clippings) == 1
                        item = clippings[0][1]['items'][0]
                        assert len(item['id']) == 32 and all(c in '0123456789abcdef' for c in item['id'])
                        assert item['text'] == 'Quoted "text" — café\nnext line'
                        assert item['layout_signature'] == 1234
                        assert all(key not in item for key in ('note', 'color', 'deleted', 'para'))
                        assert clippings[0][0].endswith(hashlib.md5(b'first.epub').hexdigest())
                if mode in ('stats-twice', 'clippings-twice'):
                    # Both repeat runs clear their acknowledged pending bits.
                    assert 'Starting second sync' in log, log[-10000:]
                    if mode == 'stats-twice':
                        assert log.count('catch-up complete') == 1, log[-10000:]
                    bit = 0x02 if mode == 'stats-twice' else 0x04
                    for entry, mask in read_sync_pending(fs).items():
                        assert not mask & bit, ('pending bit not cleared', entry, mask)
                if mode.startswith('folder-ask-skip'):
                    # Skip book keeps the unreconciled remote position for a later push to compare with.
                    parked = (fs / '.orbitink/sync_parked.bin').read_bytes()
                    used = [parked[i:i + 384] for i in range(0, len(parked), 384) if parked[i] == 1]
                    assert len(used) == 1 and used[0][4:20] == hashlib.md5(b'first.epub').digest(), parked[:40]
                if mode.startswith('feed-'):
                    feed = [path for _, path in gets if path.startswith('/api/v1/progress/changes')]
                    # The cursor is read once, before the first walk; an older server's 404 falls back.
                    assert feed == ['/api/v1/progress/changes?since=0&limit=0&device=crossink-simulator'], gets
                    first_walk = 'First walk of /read complete' in log
                    assert first_walk == (mode != 'feed-404'), log[-10000:]
                if mode in ('feed-twice', 'feed-parked', 'feed-batch-404', 'feed-batch-500'):
                    assert 'Starting second sync' in log, log[-10000:]
                    # The second run never asks per book: one feed page, then only the pending push.
                    assert not any(m == 'GET' and p.startswith('/syncs/progress') for m, p in second), second
                    feed = [path for method, path in second if method == 'GET' and 'progress/changes' in path]
                    assert feed == ['/api/v1/progress/changes?since=5&limit=10&device=crossink-simulator'], second
                    pushed = [body for path, body in second if path == '/syncs/progress']
                    batches = [body for path, body in second if path == '/api/v1/progress/batch']
                    second_id = hashlib.md5(b'second.EPUB').hexdigest()
                    if mode == 'feed-twice':
                        # The push sends its positions in one batch request, not one PUT per book.
                        assert not pushed and len(batches) == 1, second
                        items = batches[0]['items']
                        assert [i['document'] for i in items] == [second_id], batches
                        assert items[0]['device_id'] == 'crossink-simulator' and items[0]['progress'], items
                        assert 'Batch progress upload: 1 books' in log, log[-10000:]
                    elif mode == 'feed-batch-500':
                        # A failed batch fails each of its books, which stay pending for the next sync.
                        assert not pushed and len(batches) == 1, second
                        assert 'Book sync failed (parts 0x1): /read/sub/second.EPUB' in log, log[-10000:]
                        pending = (fs / '.orbitink/sync_pending.bin').read_bytes()
                        assert b'/read/sub/second.EPUB' in pending, pending
                    elif mode == 'feed-batch-404':
                        # A server without the batch route: one PUT per book for the rest of the run.
                        assert len(batches) == 1 and [b['document'] for b in pushed] == [second_id], second
                        assert 'No batch progress route' in log, log[-10000:]
                    else:
                        # The parked position was further ahead: applied, nothing uploaded.
                        assert not pushed and not batches, second
                        assert 'Comparing with a parked remote position: /read/sub/second.EPUB' in log, log[-10000:]
                    assert 'Pull done: applied=1 parked=1' in log, log[-10000:]
                    # Applying first.epub's pulled position left its pending stats for the push.
                    stats_docs = {i['document'] for p, b in second if p == '/api/v1/stats/counters/books' for i in b['items']}
                    assert hashlib.md5(b'first.epub').hexdigest() in stats_docs, second
                    # The pulled position was applied to first.epub (page 7 of 10).
                    saved = read_progress_snapshot(fs)
                    assert (saved['spine'], saved['page'], saved['pages']) == (0, 7, 10), ('pulled position not applied', saved)
                    assert saved != snapshot['first'], 'pulled position did not change saved progress'
                    # One parked slot: the unknown book (second.EPUB's was resolved).
                    parked = (fs / '.orbitink/sync_parked.bin').read_bytes()
                    slots = [parked[i:i + 384] for i in range(0, len(parked), 384)]
                    used = [slot for slot in slots if slot[0] == 1]
                    assert len(used) == 1 and used[0][4:20] == bytes.fromhex('ab' * 16), parked[:40]
                print(f'PASS: {mode} reading sync activity, request scope and payloads')
    finally:
        server.shutdown()
        server.server_close()
        thread.join()


if __name__ == '__main__':
    main()
