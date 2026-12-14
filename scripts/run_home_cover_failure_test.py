#!/usr/bin/env python3
"""Check that Home does not reload a book at every start when its cover cannot be converted.

A recent EPUB whose cover image is corrupt used to be loaded again, with the "Loading"
popup, at every Home visit and every start, because no thumbnail was ever written. The
first failure now leaves a marker beside the missing thumbnail and Home skips the book.

Runs the simulator (existing build, --env) three times on an isolated card:
  1. a book with a corrupt JPEG cover is opened, then Back to Home: the conversion fails
     once and the marker is written;
  2. a start straight into Home: no load of the book, no second conversion;
  3. the marker removed (as clearing the book's cache does): the conversion is tried again.
A control book with a valid cover gets its thumbnail once and no marker.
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

FAILED_LOG = 'Failed to generate thumb BMP from JPG cover image'
SKIPPED_LOG = 'Cover already failed to convert'


def make_epub(path: Path, corrupt: bool) -> None:
    cover = io.BytesIO()
    if corrupt:
        cover.write(b'\xff\xd8\xff\xe0garbage' * 100)
    else:
        image = Image.new('RGB', (600, 900), (200, 180, 160))
        ImageDraw.Draw(image).rectangle((50, 50, 550, 850), outline=(0, 0, 0), width=20)
        image.save(cover, 'JPEG', quality=85)
    name = 'corrupt' if corrupt else 'valid'
    with zipfile.ZipFile(path, 'w') as book:
        book.writestr('mimetype', 'application/epub+zip', compress_type=zipfile.ZIP_STORED)
        book.writestr('META-INF/container.xml', '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        book.writestr('OEBPS/content.opf', f'<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Cover {name}</dc:title><dc:identifier id="id">cover-{name}</dc:identifier><dc:language>en</dc:language><meta name="cover" content="cover-img"/></metadata><manifest><item id="cover-img" href="cover.jpg" media-type="image/jpeg"/><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/><item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest><spine toc="ncx"><itemref idref="c1"/></spine></package>')
        book.writestr('OEBPS/cover.jpg', cover.getvalue())
        book.writestr('OEBPS/c1.xhtml', '<?xml version="1.0"?><html xmlns="http://www.w3.org/1999/xhtml"><head><title>c1</title></head><body><p>' + 'Hello world. ' * 400 + '</p></body></html>')
        book.writestr('OEBPS/toc.ncx', '<?xml version="1.0"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><head/><docTitle><text>t</text></docTitle><navMap><navPoint id="n1" playOrder="1"><navLabel><text>One</text></navLabel><content src="c1.xhtml"/></navPoint></navMap></ncx>')


def run(work: Path, sd: Path, script: str) -> str:
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', CROSSPOINT_SIM_SD=str(sd),
               CROSSPOINT_SIM_INPUT_SCRIPT=script, CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_REBOOT='30000:QUIT')
    result = subprocess.run([str(program)], cwd=work, env=env, text=True, errors='replace',
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    return result.stdout


def fail(message: str, log: str) -> None:
    print(log[-6000:])
    raise SystemExit(f'FAIL: {message}')


def check_book(work: Path, corrupt: bool) -> None:
    label = 'corrupt cover' if corrupt else 'valid cover'
    sd = work / ('sd_corrupt' if corrupt else 'sd_valid')
    (sd / '.crosspoint').mkdir(parents=True)
    (sd / 'books').mkdir()
    book = '/books/cover.epub'
    make_epub(sd / 'books/cover.epub', corrupt)
    (sd / '.crosspoint/crossink-settings.json').write_text(json.dumps({'bookOrbitShortcutIds': 3, 'deviceNameSchema': 1}))
    state = sd / '.crosspoint/state.json'
    state.write_text(json.dumps({'openEpubPath': book, 'lastSleepFromReader': True, 'showBootScreen': False}))

    # 1. Open the book, then Back to Home.
    log = run(work, sd, '9000:DOWN;11000:BACK;16000:QUIT')
    if 'Entering activity: Home' not in log:
        fail(f'{label}: run 1 never reached Home', log)
    markers = list((sd / '.crosspoint').glob('epub_*/thumb_*.bmp.failed'))
    thumbs = list((sd / '.crosspoint').glob('epub_*/thumb_*_fit_v2.bmp'))
    if corrupt:
        if log.count(FAILED_LOG) != 1:
            fail(f'{label}: run 1 should fail the conversion once, saw {log.count(FAILED_LOG)}', log)
        if not markers:
            fail(f'{label}: no failure marker beside the thumbnail', log)
    else:
        if FAILED_LOG in log or markers:
            fail(f'{label}: a valid cover was marked as failed', log)
        if not thumbs:
            fail(f'{label}: no Home thumbnail written', log)
    stamps = {path: path.stat().st_mtime_ns for path in thumbs}

    # 2. Start straight into Home: nothing to load, nothing to convert.
    data = json.loads(state.read_text())
    data['lastSleepFromReader'] = False
    state.write_text(json.dumps(data))
    log = run(work, sd, '8000:QUIT')
    if 'Entering activity: Home' not in log:
        fail(f'{label}: run 2 never reached Home', log)
    if FAILED_LOG in log or SKIPPED_LOG in log:
        fail(f'{label}: Home loaded the book again at start', log)
    if any(path.stat().st_mtime_ns != stamp for path, stamp in stamps.items()):
        fail(f'{label}: Home rewrote an existing thumbnail', log)

    # 3. Clearing the cache removes the marker: the conversion is tried again.
    if corrupt:
        for marker in markers:
            marker.unlink()
        log = run(work, sd, '8000:QUIT')
        if log.count(FAILED_LOG) != 1:
            fail(f'{label}: without the marker Home should try the cover again', log)
    print(f'OK: {label}')


with tempfile.TemporaryDirectory(prefix='orbitink-home-cover-') as directory:
    work = Path(directory)
    check_book(work, corrupt=True)
    check_book(work, corrupt=False)
print('Home cover failure test passed')
