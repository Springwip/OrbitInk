#!/usr/bin/env python3
"""Check a drop cap drawn with a subset publisher font that has no 'H'.

0.1.0-beta.3 A4 report D2: Dark Matter opens its chapters with a 1.5 em first letter in a
publisher font that Calibre reduced to the letters the book uses. The drop cap was scaled
from the cap font's 'H', which that font lacks: its empty .notdef answered with a top of 0
and the "J" came out 16 times too large, filling six lines and running off the page.

Runs the simulator (existing build, --env) on an isolated card holding one book: a
paragraph opening with <span style="font-size:1.5em">J</span> in the fixture font
test/fixtures/drop-cap/NotoSans-subset-no-H.ttf, then plain paragraphs. The book is opened
straight from boot and the page captured. In the left quarter of the page, where the cap
sits, ink must start no higher than the first line of text and stop within the few lines the
cap spans; the plain paragraphs under it must keep their left margin clear of the cap.
"""
from pathlib import Path
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--env', default='eego-a4-simulator', choices=('eego-a4-simulator', 'metalio-4plus-simulator'))
args = parser.parse_args()
program = root / '.pio/build' / args.env / 'program'
sys.path.insert(0, str(root / 'test/integration/harness'))
from formats import write_progress_bin  # noqa: E402

FONT = root / 'test/fixtures/drop-cap/NotoSans-subset-no-H.ttf'
SENTENCE = '’aime le jeudi soir. Une phrase assez longue pour remplir le paragraphe à côté de la lettrine, qui continue encore.'
PLAIN = 'C’est un moment agréable, une parenthèse dans la semaine.'


def make_epub(path: Path) -> None:
    chapter = ('<html xmlns="http://www.w3.org/1999/xhtml"><head><title>Un</title>'
               '<link rel="stylesheet" href="style.css"/></head><body>'
               f'<p class="open"><span class="cap">J</span>{SENTENCE}</p>'
               + ''.join(f'<p>{PLAIN}</p>' for _ in range(8)) + '</body></html>')
    css = ("@font-face{font-family:DigitMed;src:url('digit.ttf')} .open{font-family:DigitMed;text-indent:0} "
           ".cap{font-size:1.5em;line-height:1}")
    opf = ('<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">'
           '<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">drop-cap-subset</dc:identifier>'
           '<dc:title>Drop cap</dc:title><dc:language>fr</dc:language></metadata><manifest>'
           '<item id="c" href="c.xhtml" media-type="application/xhtml+xml"/>'
           '<item id="css" href="style.css" media-type="text/css"/>'
           '<item id="f" href="digit.ttf" media-type="font/ttf"/></manifest><spine><itemref idref="c"/></spine></package>')
    with zipfile.ZipFile(path, 'w') as book:
        book.writestr('mimetype', 'application/epub+zip', compress_type=zipfile.ZIP_STORED)
        book.writestr('META-INF/container.xml', '<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>', compress_type=zipfile.ZIP_DEFLATED)
        book.writestr('OEBPS/content.opf', opf, compress_type=zipfile.ZIP_DEFLATED)
        book.writestr('OEBPS/style.css', css, compress_type=zipfile.ZIP_DEFLATED)
        book.writestr('OEBPS/c.xhtml', chapter, compress_type=zipfile.ZIP_DEFLATED)
        book.writestr('OEBPS/digit.ttf', FONT.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)


def cache_dir(orbitink: Path, sim_path: str) -> Path:
    h = 14695981039346656037  # Epub::cachePathForFilePath: FNV-1a 64-bit of the path
    for b in sim_path.encode():
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return orbitink / f'epub_{h}'


with tempfile.TemporaryDirectory() as tmp:
    sd = Path(tmp) / 'sd'
    orbitink = sd / '.orbitink'
    orbitink.mkdir(parents=True)
    (sd / 'books').mkdir()
    sim_path = '/books/drop-cap.epub'
    make_epub(sd / 'books/drop-cap.epub')
    (orbitink / 'state.json').write_text(json.dumps({'openEpubPath': sim_path, 'lastSleepFromReader': True,
                                                     'showBootScreen': False}))
    cache = cache_dir(orbitink, sim_path)
    cache.mkdir()
    write_progress_bin(cache / 'progress.bin', 0, 0, 1)
    shot = Path(tmp) / 'page.bmp'
    env = {**os.environ, 'CROSSPOINT_SIM_SD': str(sd), 'CROSSPOINT_SIM_SCREENSHOTS': f'9000:{shot}',
           'CROSSPOINT_SIM_INPUT_SCRIPT': '10500:QUIT', 'CROSSPOINT_SIM_WAKE_REASON': 'power',
           'CROSSINK_SIM_FROZEN_UTC': '1765870000'}
    command = [str(program)]
    # Like scripts/simulator_gallery.py: on a CI runner without a display, SDL's offscreen
    # driver reads the window back all black, so the capture goes through Xvfb when it exists.
    if sys.platform.startswith('linux') and not os.environ.get('DISPLAY') and shutil.which('xvfb-run'):
        command = ['xvfb-run', '-a', '-s', '-screen 0 2000x2000x24', *command]
    elif not os.environ.get('DISPLAY'):
        env['SDL_VIDEODRIVER'] = 'offscreen'
    run = subprocess.run(command, cwd=tmp, env=env, capture_output=True, timeout=120)
    def fail(message: str) -> None:
        print(run.stdout.decode(errors='replace')[-3000:])
        print(run.stderr.decode(errors='replace')[-3000:])
        keep = os.environ.get('DROP_CAP_FAILED_PAGE')
        if keep and shot.is_file():
            Path(keep).parent.mkdir(parents=True, exist_ok=True)
            from PIL import Image
            Image.open(shot).save(keep)
            print(f'page capture kept in {keep}')
        sys.exit(message)

    if not shot.is_file():
        fail('FAIL: no page capture')
    from PIL import Image
    page = Image.open(shot).convert('L')
    if os.environ.get('DROP_CAP_KEEP'):
        page.save(os.environ['DROP_CAP_KEEP'])
    width, height = page.size
    pixels = page.load()
    low, high = page.getextrema()
    if low == high:
        fail(f'FAIL: the page capture is one flat shade ({low}): the simulator window was not read back')

    def ink_rows(x0: int, x1: int) -> list[int]:
        return [y for y in range(height) if any(pixels[x, y] < 128 for x in range(x0, x1))]

    # The text lines, read in the right half: the first one is the cap's first line.
    text_rows = ink_rows(width // 2, width - width // 20)
    if not text_rows:
        fail('FAIL: no text on the page')
    first_top = text_rows[0]
    first_bottom = first_top
    while first_bottom + 1 in text_rows:
        first_bottom += 1
    line = max(8, first_bottom - first_top + 1)
    cap_rows = [y for y in ink_rows(width // 20, width // 4) if y < height - 3 * line]
    if not cap_rows:
        fail('FAIL: no drop cap ink in the left quarter')
    # The cap may reach the font's ascender, a little above the first line's tallest letter
    # ('l', 'd'), never a line higher.
    top_ok = cap_rows[0] >= first_top - line // 3
    # The cap spans two lines. Below its third line, the left quarter holds only ordinary
    # text, whose strokes never make a solid run as long as a line is tall; the oversized cap
    # (D2) was a solid shape there.
    longest = 0
    for y in range(first_top + 3 * line, height - 3 * line):
        streak = 0
        for x in range(width // 20, width // 4):
            streak = streak + 1 if pixels[x, y] < 128 else 0
            longest = max(longest, streak)
    dense_ok = longest < line
    print(f'first text line {first_top}-{first_bottom}, cap ink from {cap_rows[0]}, longest solid run below '
          f'the cap {longest} px (line {line} px)')
    if not (top_ok and dense_ok):
        fail('FAIL: the drop cap rises above its first line or covers the page (D2)')
    print('PASS: a subset publisher font without H keeps its drop cap inside its lines')
