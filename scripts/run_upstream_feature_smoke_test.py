#!/usr/bin/env python3
"""Exercise GIF and cover-overlay rendering with an isolated simulator SD card.

Requires Pillow and an existing simulator build (--env, EEGO A4 by default). Does not
emulate e-ink waveforms. Also checks that a cover converted before the panel reported its
gray levels is removed when the tagged copy is written.
"""
from pathlib import Path
from PIL import Image, ImageDraw
import argparse
import os
import subprocess
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--env', default='eego-a4-simulator', choices=('eego-a4-simulator', 'metalio-4plus-simulator'))
args = parser.parse_args()
SCREEN_SIZES = {'eego-a4-simulator': (552, 768), 'metalio-4plus-simulator': (684, 1216)}
with tempfile.TemporaryDirectory(prefix='crossink-upstream-features-') as directory:
    work = Path(directory)
    sd = work / 'fs_'
    sd.mkdir()
    cover = Image.new('RGB', (80, 80), 'white')
    ImageDraw.Draw(cover).rectangle((40, 0, 79, 79), fill='black')
    cover.save(sd / 'cover.gif', interlace=False)
    Image.new('RGB', (80, 80), (128, 128, 128)).save(sd / 'midtone.gif', interlace=False)
    # beta.3 n° 12: a flat light gray in each in-book image format.
    light = Image.new('RGB', (16, 16), (215, 215, 215))
    light.save(sd / 'light.gif', interlace=False)
    light.save(sd / 'light.png')
    light.save(sd / 'light.jpg', quality=100, subsampling=0)
    # Overlays at the simulator's portrait screen size, with the mark at (w/4, h/2) where the
    # check reads it (a 480x800 overlay is scaled on other screens and the mark moves).
    width, height = SCREEN_SIZES[args.env]
    for suffix in ('bmp', 'png'):
        overlay = Image.new('RGBA' if suffix == 'png' else 'RGB', (width, height),
                            (255, 255, 255, 0) if suffix == 'png' else 'white')
        ImageDraw.Draw(overlay).rectangle((width // 4 - 10, height // 2 - 10, width // 4 + 10, height // 2 + 10),
                                          fill=(128, 128, 128) if suffix == 'bmp' else 'black')
        overlay.save(sd / ('overlay.' + suffix))
    (sd / 'port.txt').write_text('TXT cover fixture.\n')
    Image.new('RGB', (80, 80), (90, 90, 90)).save(sd / 'port.bmp')
    with zipfile.ZipFile(sd / 'port.epub', 'w') as book:
        book.writestr('mimetype', 'application/epub+zip')
        book.writestr('META-INF/container.xml', '<?xml version="1.0"?><container xmlns="urn:oasis:names:tc:opendocument:xmlns:container" version="1.0"><rootfiles><rootfile full-path="content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        book.writestr('content.opf', '''<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:identifier id="id">crossink-gif-port-fixture</dc:identifier><dc:title>GIF Port</dc:title><dc:language>en</dc:language><meta name="cover" content="cover"/></metadata><manifest><item id="cover" href="cover.gif" media-type="image/gif" properties="cover-image"/><item id="chapter" href="chapter.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="chapter"/></spine></package>''')
        book.writestr('chapter.xhtml', '<html xmlns="http://www.w3.org/1999/xhtml"><body><p>GIF image fixture.</p><img src="cover.gif"/></body></html>')
        book.write(sd / 'cover.gif', 'cover.gif')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               CROSSINK_SIMULATOR_SMOKE_TEST='1', CROSSINK_SIMULATOR_SMOKE_BOOK='/port.epub', CROSSINK_SIMULATOR_SMOKE_UPSTREAM_FEATURES='1')
    result = subprocess.run([str(root / '.pio/build' / args.env / 'program')], cwd=work, env=env,
                            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    print(result.stdout)
    raise SystemExit(result.returncode)
