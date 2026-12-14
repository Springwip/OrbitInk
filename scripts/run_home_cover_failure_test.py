#!/usr/bin/env python3
"""Check that Home does not reload a book at every start when its cover cannot be converted.

A recent EPUB whose cover image is corrupt used to be loaded again, with the "Loading"
popup, at every Home visit and every start, because no thumbnail was ever written. The
first failure caused by the image itself now leaves a marker beside the missing thumbnail
and Home skips the book.

Runs the simulator (existing build, --env) on isolated cards:
  - corrupt JPEG cover, then corrupt GIF cover:
      1. the book is opened, then Back to Home: the conversion fails once, the marker is written;
      2. a start straight into Home: no load of the book, no second conversion;
      3. the marker removed (as deleting the book's cache does): the conversion is tried again;
  - valid JPEG cover: the thumbnail is written once, no marker;
  - valid JPEG cover with too little memory on the first visit: the failure leaves no marker,
    and the next start writes the thumbnail.
"""
from pathlib import Path
import argparse
import io
import json
import os
import subprocess
import tempfile
import zipfile

from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--env', default='eego-a4-simulator', choices=('eego-a4-simulator', 'metalio-4plus-simulator'))
args = parser.parse_args()
program = root / '.pio/build' / args.env / 'program'

FAILED_LOG = {'jpeg': 'Failed to generate thumb BMP from JPG cover image', 'gif': '[ERR] [GIF] Invalid GIF header'}
SKIPPED_LOG = 'Cover already failed to convert'
LOW_MEMORY_LOG = 'Not enough heap for JPEG decoder'
# Below the JPEG converter's floor (decoder + 32 KB) but enough for Home and the reader.
LOW_MEMORY_ENV = {'CROSSINK_SIMULATOR_INTERNAL_FREE': '50000'}


def make_epub(path: Path, corrupt: bool, kind: str) -> None:
    cover = io.BytesIO()
    if corrupt:
        cover.write((b'\xff\xd8\xff\xe0' if kind == 'jpeg' else b'GIF8') + b'garbage' * 100)
    else:
        image = Image.new('RGB', (600, 900), (200, 180, 160))
        ImageDraw.Draw(image).rectangle((50, 50, 550, 850), outline=(0, 0, 0), width=20)
        image.save(cover, 'JPEG', quality=85)
    href, media = ('cover.jpg', 'image/jpeg') if kind == 'jpeg' else ('cover.gif', 'image/gif')
    name = f'{"corrupt" if corrupt else "valid"}-{kind}'
    with zipfile.ZipFile(path, 'w') as book:
        book.writestr('mimetype', 'application/epub+zip', compress_type=zipfile.ZIP_STORED)
        book.writestr('META-INF/container.xml', '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        book.writestr('OEBPS/content.opf', f'<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Cover {name}</dc:title><dc:identifier id="id">cover-{name}</dc:identifier><dc:language>en</dc:language><meta name="cover" content="cover-img"/></metadata><manifest><item id="cover-img" href="{href}" media-type="{media}"/><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/><item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest><spine toc="ncx"><itemref idref="c1"/></spine></package>')
        book.writestr(f'OEBPS/{href}', cover.getvalue())
        book.writestr('OEBPS/c1.xhtml', '<?xml version="1.0"?><html xmlns="http://www.w3.org/1999/xhtml"><head><title>c1</title></head><body><p>' + 'Hello world. ' * 400 + '</p></body></html>')
        book.writestr('OEBPS/toc.ncx', '<?xml version="1.0"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><head/><docTitle><text>t</text></docTitle><navMap><navPoint id="n1" playOrder="1"><navLabel><text>One</text></navLabel><content src="c1.xhtml"/></navPoint></navMap></ncx>')


def run(work: Path, sd: Path, script: str, extra_env: dict | None = None) -> str:
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', CROSSPOINT_SIM_SD=str(sd),
               CROSSPOINT_SIM_INPUT_SCRIPT=script, CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_REBOOT='30000:QUIT',
               **(extra_env or {}))
    result = subprocess.run([str(program)], cwd=work, env=env, text=True, errors='replace',
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    return result.stdout


def fail(message: str, log: str) -> None:
    print(log[-6000:])
    raise SystemExit(f'FAIL: {message}')


class Card:
    def __init__(self, work: Path, name: str, corrupt: bool, kind: str):
        self.work = work
        self.sd = work / name
        (self.sd / '.crosspoint').mkdir(parents=True)
        (self.sd / 'books').mkdir()
        make_epub(self.sd / 'books/cover.epub', corrupt, kind)
        (self.sd / '.crosspoint/crossink-settings.json').write_text(
            json.dumps({'bookOrbitShortcutIds': 3, 'deviceNameSchema': 1}))
        self.state = self.sd / '.crosspoint/state.json'
        self.state.write_text(
            json.dumps({'openEpubPath': '/books/cover.epub', 'lastSleepFromReader': True, 'showBootScreen': False}))

    def open_then_home(self, label: str, extra_env: dict | None = None) -> str:
        log = run(self.work, self.sd, '9000:DOWN;11000:BACK;16000:QUIT', extra_env)
        if 'Entering activity: Home' not in log:
            fail(f'{label}: the first run never reached Home', log)
        data = json.loads(self.state.read_text())
        data['lastSleepFromReader'] = False
        self.state.write_text(json.dumps(data))
        return log

    def start_home(self, label: str) -> str:
        log = run(self.work, self.sd, '8000:QUIT')
        if 'Entering activity: Home' not in log:
            fail(f'{label}: a start never reached Home', log)
        return log

    def markers(self) -> list[Path]:
        return list((self.sd / '.crosspoint').glob('epub_*/thumb_*.bmp.failed'))

    def thumbs(self) -> list[Path]:
        return list((self.sd / '.crosspoint').glob('epub_*/thumb_*_fit_v2.bmp'))


def check_corrupt(work: Path, kind: str) -> None:
    label = f'corrupt {kind} cover'
    failed = FAILED_LOG[kind]
    card = Card(work, f'sd_corrupt_{kind}', True, kind)
    log = card.open_then_home(label)
    if log.count(failed) != 1:
        fail(f'{label}: the first visit should fail the conversion once, saw {log.count(failed)}', log)
    markers = card.markers()
    if not markers:
        fail(f'{label}: no failure marker beside the thumbnail', log)
    log = card.start_home(label)
    if failed in log or SKIPPED_LOG in log:
        fail(f'{label}: Home loaded the book again at start', log)
    for marker in markers:
        marker.unlink()
    log = card.start_home(label)
    if log.count(failed) != 1:
        fail(f'{label}: without the marker Home should try the cover again', log)
    print(f'OK: {label}')


def check_valid(work: Path) -> None:
    label = 'valid cover'
    card = Card(work, 'sd_valid', False, 'jpeg')
    log = card.open_then_home(label)
    thumbs = card.thumbs()
    if FAILED_LOG['jpeg'] in log or card.markers():
        fail(f'{label}: a valid cover was marked as failed', log)
    if not thumbs:
        fail(f'{label}: no Home thumbnail written', log)
    stamps = {path: path.stat().st_mtime_ns for path in thumbs}
    log = card.start_home(label)
    if FAILED_LOG['jpeg'] in log or any(path.stat().st_mtime_ns != stamp for path, stamp in stamps.items()):
        fail(f'{label}: Home converted the cover again', log)
    print(f'OK: {label}')


def check_low_memory(work: Path) -> None:
    label = 'valid cover, low memory first'
    card = Card(work, 'sd_low_memory', False, 'jpeg')
    log = card.open_then_home(label, LOW_MEMORY_ENV)
    if LOW_MEMORY_LOG not in log:
        fail(f'{label}: the conversion did not run short of memory', log)
    if card.markers():
        fail(f'{label}: a lack of memory was remembered as a bad cover', log)
    log = card.start_home(label)
    if not card.thumbs():
        fail(f'{label}: the next start did not write the thumbnail', log)
    print(f'OK: {label}')


with tempfile.TemporaryDirectory(prefix='orbitink-home-cover-') as directory:
    work = Path(directory)
    check_corrupt(work, 'jpeg')
    check_corrupt(work, 'gif')
    check_valid(work)
    check_low_memory(work)
print('Home cover failure test passed')
