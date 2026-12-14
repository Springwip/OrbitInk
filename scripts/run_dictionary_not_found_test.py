#!/usr/bin/env python3
"""Check the dictionary's "not found" screen on the OrbitInk theme of a touch reader.

The screen follows the definition screen (R3 06-dictionary): the Dictionary heading with its
back arrow, the looked-up word, and two buttons at the bottom, Create clipping on the left
and Change source on the right, where the definition screen has it. Before, it kept the
legacy title ("Dictionary: Not Found") and two full-width outlined buttons.

Runs the simulator (existing build, --env) on an isolated card: a book, a dictionary that
holds none of its words, and the Confirm long press set to Look up word. For each of the
three touch targets, a fresh run opens the book, looks up the selected word, then taps:
  - Change source: the dictionary picker opens;
  - Create clipping: the clipping selection opens;
  - the back arrow: neither opens and the word selection closes.
A fourth run gives the dictionary a synonym file, so the lookup first asks whether to search
alternate forms (Yes, No and Create clipping buttons). Confirm answers Yes, the word is still
not found, and a tap lands in the gap between the two R3 buttons, where the prompt had its
Create clipping button: nothing may open (the prompt's touch layout must not stay live).
A tap where the legacy layout had its buttons would open something else, so the checks
also prove the R3 layout is the one drawn.
"""
from pathlib import Path
import argparse
import json
import os
import struct
import subprocess
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--env', default='eego-a4-simulator', choices=('eego-a4-simulator', 'metalio-4plus-simulator'))
args = parser.parse_args()
program = root / '.pio/build' / args.env / 'program'

METALIO = args.env.startswith('metalio')
HEIGHT = 1216 if METALIO else 768


def r3(reference: int) -> int:
    """OrbitInkTokens::r3: A4 reference pixels to the device's."""
    return (reference * 684 + 276) // 552 if METALIO else reference


def button_center(right: bool) -> tuple[int, int]:
    # DictionaryLookupController::r3NotFoundButton: 246 x 76 at 100 reference px above the bottom.
    top = HEIGHT - (r3(768) - r3(668))
    left = r3(282) if right else r3(24)
    return (left + (r3(282 + 246 if right else 24 + 246) - left) // 2, top + (r3(744) - r3(668)) // 2)


BACK = (r3(24) + (r3(100) - r3(24)) // 2, r3(48) + (r3(124) - r3(48)) // 2)
LOOKUP_WORD = 21  # CrossPointSettings::LONG_MENU_LOOKUP_WORD


def make_epub(path: Path) -> None:
    with zipfile.ZipFile(path, 'w') as book:
        book.writestr('mimetype', 'application/epub+zip', compress_type=zipfile.ZIP_STORED)
        book.writestr('META-INF/container.xml', '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles></container>')
        book.writestr('OEBPS/content.opf', '<?xml version="1.0"?><package xmlns="http://www.idpf.org/2007/opf" version="2.0" unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Lookup</dc:title><dc:identifier id="id">dictionary-not-found</dc:identifier><dc:language>en</dc:language></metadata><manifest><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/><item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/></manifest><spine toc="ncx"><itemref idref="c1"/></spine></package>')
        book.writestr('OEBPS/c1.xhtml', '<?xml version="1.0"?><html xmlns="http://www.w3.org/1999/xhtml"><head><title>c1</title></head><body><p>' + 'Morning light crossed the quiet harbour. ' * 60 + '</p></body></html>')
        book.writestr('OEBPS/toc.ncx', '<?xml version="1.0"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><head/><docTitle><text>t</text></docTitle><navMap><navPoint id="n1" playOrder="1"><navLabel><text>One</text></navLabel><content src="c1.xhtml"/></navPoint></navMap></ncx>')


def make_dictionary(folder: Path, synonyms: bool) -> None:
    """A StarDict dictionary whose only entry is in no sentence of the book."""
    folder.mkdir(parents=True)
    word, definition = b'zebra', b'n. An animal with black and white stripes.'
    index = word + b'\0' + struct.pack('>II', 0, len(definition))
    (folder / 'test.idx').write_bytes(index)
    (folder / 'test.dict').write_bytes(definition)
    (folder / 'test.ifo').write_text("StarDict's dict ifo file\nversion=2.4.2\nbookname=Test\nwordcount=1\n"
                                     f"idxfilesize={len(index)}\nsametypesequence=m\n")
    if synonyms:
        # A .syn file makes the lookup offer alternate forms (Dictionary::hasAltFormsAt).
        (folder / 'test.syn').write_bytes(b'zebras\0' + struct.pack('>I', 0))


def run(work: Path, name: str, tap: tuple[int, int], alt_forms: bool) -> str:
    sd = work / name
    (sd / '.crosspoint').mkdir(parents=True)
    (sd / 'books').mkdir()
    make_epub(sd / 'books' / 'lookup.epub')
    make_dictionary(sd / 'dictionaries' / 'Test', alt_forms)
    (sd / '.crosspoint' / 'dictionary.bin').write_text('/dictionaries/Test/test')
    (sd / '.crosspoint' / 'crossink-settings.json').write_text(json.dumps({'longPressMenuAction': LOOKUP_WORD}))
    (sd / '.crosspoint' / 'state.json').write_text(json.dumps(
        {'openEpubPath': '/books/lookup.epub', 'lastSleepFromReader': True, 'showBootScreen': False}))
    # Long press selects a word, Confirm looks it up; with alternate forms, Confirm answers Yes.
    steps = '6000:CONFIRM:1200;9500:CONFIRM;' + ('13000:CONFIRM;' if alt_forms else '')
    tap_at = 16500 if alt_forms else 13000
    script = f'{steps}{tap_at}:TAP:{tap[0]},{tap[1]};{tap_at + 3000}:QUIT'
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', CROSSPOINT_SIM_SD=str(sd),
               CROSSPOINT_SIM_INPUT_SCRIPT=script, CROSSPOINT_SIM_INPUT_SCRIPT_AFTER_REBOOT='30000:QUIT')
    result = subprocess.run([str(program)], cwd=sd.parent, env=env, text=True, errors='replace',
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
    return result.stdout


def fail(message: str, log: str) -> None:
    print(log[-6000:])
    raise SystemExit(f'FAIL: {message}')


def entered(log: str, activity: str) -> bool:
    return f'Entering activity: {activity}\n' in log


with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    # Gap between the two R3 buttons, inside the prompt's full-width bottom button.
    gap = ((r3(270) + r3(282)) // 2, button_center(False)[1])
    cases = (('change-source', button_center(True), 'DictionarySelect', False),
             ('create-clipping', button_center(False), 'ClipSelection', False),
             ('back', BACK, None, False),
             ('alt-forms-then-gap', gap, None, True))
    for name, tap, expected, alt_forms in cases:
        log = run(work, name, tap, alt_forms)
        if alt_forms and 'Exiting activity: DictionaryWordSelect' in log:
            fail(f'{name}: a tap between the buttons closed the word selection', log)
        if not entered(log, 'DictionaryWordSelect'):
            fail(f'{name}: the Confirm long press did not open the word selection', log)
        for activity in ('DictionarySelect', 'ClipSelection'):
            if entered(log, activity) != (activity == expected):
                fail(f'{name}: tap at {tap} {"did not open" if activity == expected else "opened"} {activity}', log)
        if expected is None and not alt_forms and 'Exiting activity: DictionaryWordSelect' not in log:
            fail(f'{name}: the back arrow did not close the word selection', log)
        print(f'OK: {name} ({tap[0]},{tap[1]})')
print('Dictionary not-found screen test passed')
