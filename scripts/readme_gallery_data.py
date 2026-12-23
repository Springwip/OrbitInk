"""Invented books, text and dictionary entries for scripts/readme_gallery.py.

Every title, author, sentence and definition here is made up for the README
screenshots. The covers are drawn from simple shapes so the firmware's own
dithering has something to work on.
"""

from __future__ import annotations

import io
import math
import random
import zipfile
from dataclasses import dataclass, field
from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parents[1]
SERIF = ROOT / "lib/EpdFont/builtinFonts/source/Bitter/Bitter-Bold.ttf"
SERIF_ITALIC = ROOT / "lib/EpdFont/builtinFonts/source/Bitter/Bitter-Italic.ttf"


@dataclass
class Book:
    slug: str
    title: str
    author: str
    art: str  # rings, peaks, sun, waves, stripes, dots
    dark: bool = False
    series: str = ""
    chapters: list[tuple[str, str]] = field(default_factory=list)
    summary: str = ""  # the OPF description, shown as the synopsis in Book details


# The book open on the reader. Its first chapter is what the reader capture shows.
ALMANAC_CHAPTERS = [
    ("I. The Keeper's Log", """\
The lamp at Carrow Point had not missed a night in sixty-one years, and Ines Albarran did not intend to be the keeper who broke the run. She climbed the spiral stair at dusk with the oil can in one hand and the logbook under her arm, counting the steps the way her grandmother had taught her: one hundred and twelve, and a small one at the top that nobody ever counted.
From the gallery the whole bay lay open beneath her. The tide was turning, and the fishing boats were already threading their way home between the shoals, each one a slow lantern on the dark water. She knew most of them by the rhythm of their engines. The Marguerite coughed twice before every wave; the Saint Brendan never coughed at all.
She trimmed the wick, polished the great lens until her own reflection swam in it, and wrote the date in the log in her careful, upright hand. Wind from the west, moderate. Sea calm. Visibility good. Below it, in smaller letters, she added a line that was not part of the official record: The swallows have left the cliff.
It was the sort of observation the harbour office had no use for, and she wrote it anyway. Her grandmother's logs were full of them, a parallel almanac of small events tucked between the columns of wind and weather: the first frost, the night the porpoises came into the bay, the winter the old pier finally surrendered to the sea.
When the light was burning steadily she sat on the iron bench and opened the oldest of those logs, its leather spine soft as a glove. The handwriting changed as the years passed, growing larger and more deliberate, but the voice never did. Every lighthouse, her grandmother had written on the first page, is a promise kept to strangers: someone is watching, someone will keep watch tomorrow.
Ines read the sentence twice, then looked out at the boats coming home. Somewhere beyond the headland a foghorn sounded, low and patient, and the beam of Carrow Point swept across the water to answer it."""),
    ("II. Inventory", """\
The inventory arrived in a brown envelope with the harbour office seal: a list of every object the lighthouse was supposed to contain, from the brass telescope to the forty-two spare mantles in the storeroom. Ines spent the morning counting, and by noon she had found everything except the telescope and one mantle, which she suspected had never existed at all."""),
]

BOOKS = [
    Book("lighthouse-keepers-almanac", "The Lighthouse Keeper's Almanac", "Mara Ellison", "rings", True,
         "The Keeper's Log", ALMANAC_CHAPTERS,
         "For sixty-one years the lamp at Carrow Point has never missed a night. Ines Albarran means "
         "to keep it that way, one logbook entry at a time, while the harbour below her changes "
         "with every tide."),
    Book("salt-and-starlight", "Salt and Starlight", "Theo Marchetti", "waves"),
    Book("a-garden-in-winter", "A Garden in Winter", "Ilse Brandt", "sun", True),
    Book("the-cartographers-daughter", "The Cartographer's Daughter", "Noor Haddad", "stripes"),
    Book("the-quiet-orchard", "The Quiet Orchard", "Jun Okafor", "stripes"),
    Book("ember-and-ash", "Ember and Ash", "Lena Marchetti", "rings", True),
    Book("tides-of-velmora", "Tides of Velmora", "Ruth Abernathy", "peaks"),
    Book("the-clockmakers-apprentice", "The Clockmaker's Apprentice", "Samir Haddad", "sun", True),
    Book("glass-harbor", "Glass Harbor", "Elodie Brandt", "peaks"),
    Book("the-long-field", "The Long Field", "Callum Reyes", "sun", True),
    Book("midnight-at-the-observatory", "Midnight at the Observatory", "Nadia Petrova", "stripes"),
    Book("small-hours", "Small Hours", "Hugo Lindqvist", "rings", True),
    Book("the-paper-lantern", "The Paper Lantern", "Aiko Tanabe", "dots"),
    Book("northern-crossing", "Northern Crossing", "Ingrid Solberg", "waves", True),
    Book("letters-from-the-coast", "Letters from the Coast", "Mara Ellison", "waves", False, "The Keeper's Log"),
    Book("the-weavers-map", "The Weaver's Map", "Amara Osei", "dots", True),
    Book("an-atlas-of-rain", "An Atlas of Rain", "Felix Moreau", "stripes", True),
    Book("the-orchard-keeper", "The Orchard Keeper's Year", "Jun Okafor", "peaks", True),
    Book("stone-and-feather", "Stone and Feather", "Clara Wynn", "dots"),
    Book("the-last-ferry", "The Last Ferry", "Tomas Ruiz", "waves"),
    Book("a-season-of-kites", "A Season of Kites", "Priya Raman", "sun"),
    Book("the-silver-archive", "The Silver Archive", "Oskar Lind", "rings"),
    Book("harbour-lights", "Harbour Lights", "Mara Ellison", "dots", True, "The Keeper's Log"),
    Book("under-the-linden", "Under the Linden", "Ilse Brandt", "peaks"),
]

# Definitions for words of the reader page, in the StarDict "m" (plain text) type.
DICTIONARY = {
    "almanac": "noun. A yearly calendar of days, tides, weather and small notes, kept to plan the year ahead.",
    "bay": "noun. A broad curve of coast where the sea reaches into the land.",
    "dusk": "noun. The darker part of twilight, just before night.",
    "foghorn": "noun. A deep horn sounded to warn ships in fog.",
    "gallery": "noun. The narrow balcony that runs around the top of a lighthouse.",
    "headland": "noun. A high point of land that juts out into the sea.",
    "keeper": "noun. A person who looks after a lighthouse and keeps its lamp burning.",
    "lantern": "noun. A lamp with a transparent case that protects its flame.",
    "lighthouse": "noun. A tower with a bright light that guides ships at night.",
    "log": "noun. A daily written record of a voyage or of a lighthouse's watch.",
    "porpoise": "noun. A small, round-snouted sea mammal related to the dolphin.",
    "shoal": "noun. A place where the sea is shallow, often hidden at high tide.",
    "spiral": "adjective. Winding around a centre while rising, like a corkscrew.",
    "swallow": "noun. A small, fast migratory bird with a forked tail.",
    "tide": "noun. The regular rise and fall of the sea, caused by the moon.",
    "wick": "noun. The cord in a lamp that draws up oil to feed the flame.",
}


def font(path: Path, size: int):
    from PIL import ImageFont
    return ImageFont.truetype(str(path), size)


def draw_art(draw, art: str, box: tuple[int, int, int, int], ink: int, paper: int, seed: int) -> None:
    left, top, right, bottom = box
    width, height = right - left, bottom - top
    cx, cy = left + width // 2, top + height // 2
    rng = random.Random(seed)
    if art == "rings":
        for r in range(min(width, height) // 2 - 10, 10, -22):
            draw.ellipse((cx - r, cy - r, cx + r, cy + r), outline=ink, width=9)
    elif art == "peaks":
        for i in range(7):
            x = left + rng.randint(0, width)
            h = rng.randint(height // 4, height // 2)
            w = rng.randint(60, 140)
            draw.polygon([(x - w, bottom), (x, bottom - h), (x + w, bottom)], fill=ink)
            draw.polygon([(x - w // 3, bottom - h * 2 // 3), (x, bottom - h), (x + w // 3, bottom - h * 2 // 3)],
                         fill=paper)
    elif art == "sun":
        r = min(width, height) // 3
        draw.ellipse((cx - r, cy - r - 30, cx + r, cy + r - 30), fill=ink)
        for i in range(10):
            y = cy + r // 2 + i * 18
            amplitude = 6 + i
            points = [(x, y + amplitude * math.sin(x / 23 + i)) for x in range(left, right, 6)]
            draw.line(points, fill=ink, width=4 + i // 3)
    elif art == "waves":
        for i in range(14):
            y = top + 30 + i * (height - 60) // 14
            points = [(x, y + 14 * math.sin(x / 40 + i * 0.7)) for x in range(left, right, 5)]
            draw.line(points, fill=ink, width=7)
    elif art == "stripes":
        for i in range(0, height, 26):
            draw.rectangle((left, top + i, right, top + i + 11 + (i // 26) % 3 * 3), fill=ink)
    elif art == "dots":
        for y in range(top + 20, bottom - 10, 34):
            for x in range(left + 20, right - 10, 34):
                r = 4 + ((x * 7 + y * 3 + seed) % 9)
                draw.ellipse((x - r, y - r, x + r, y + r), fill=ink)


def cover_jpeg(book: Book, index: int, size: tuple[int, int] = (600, 900)) -> bytes:
    from PIL import Image, ImageDraw
    width, height = size
    paper, ink = (20, 235) if book.dark else (245, 25)
    image = Image.new("L", size, paper)
    draw = ImageDraw.Draw(image)
    title_font = font(SERIF, 56)
    author_font = font(SERIF_ITALIC, 30)
    words, lines, line = book.title.split(), [], ""
    for word in words:
        candidate = f"{line} {word}".strip()
        if draw.textlength(candidate, font=title_font) > width - 90 and line:
            lines.append(line)
            line = word
        else:
            line = candidate
    lines.append(line)
    y = 90  # below what Home crops from a 2:3 cover
    for text in lines:
        draw.text((45, y), text, font=title_font, fill=ink)
        y += 66
    draw.text((45, y + 10), book.author, font=author_font, fill=ink)
    draw_art(draw, book.art, (40, y + 90, width - 40, height - 40), ink, paper, index)
    out = io.BytesIO()
    image.convert("RGB").save(out, "JPEG", quality=85)
    return out.getvalue()


def paragraphs_xhtml(title: str, text: str) -> str:
    body = "\n".join(f"<p>{escape(p)}</p>" for p in text.split("\n") if p.strip())
    return f"""<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE html>
<html xmlns="http://www.w3.org/1999/xhtml" xml:lang="en" lang="en">
<head><title>{escape(title)}</title><link rel="stylesheet" type="text/css" href="style.css"/></head>
<body><h2>{escape(title)}</h2>
{body}
</body></html>
"""


STYLE = "p { text-indent: 1.2em; margin: 0; text-align: justify; } h2 { text-align: center; margin: 1em 0; }"


def filler_chapters(book: Book) -> list[tuple[str, str]]:
    text = (f"This is the opening of {book.title}, an invented book by {book.author} made for the OrbitInk "
            "screenshots. Its pages exist only so the catalog, the library and the reader have something "
            "to show.\n") * 6
    return [("Chapter One", text), ("Chapter Two", text)]


def write_epub(book: Book, index: int, dest: Path) -> None:
    chapters = book.chapters or filler_chapters(book)
    uid = f"orbitink-gallery-{book.slug}"
    manifest = ['<item id="css" href="style.css" media-type="text/css"/>',
                '<item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>',
                '<item id="cover" href="cover.jpg" media-type="image/jpeg" properties="cover-image"/>']
    spine, nav = [], []
    for i, (title, _) in enumerate(chapters, 1):
        manifest.append(f'<item id="c{i}" href="c{i}.xhtml" media-type="application/xhtml+xml"/>')
        spine.append(f'<itemref idref="c{i}"/>')
        nav.append(f'<li><a href="c{i}.xhtml">{escape(title)}</a></li>')
    series = ""
    if book.series:
        series = (f'<meta property="belongs-to-collection" id="series">{escape(book.series)}</meta>'
                  '<meta refines="#series" property="collection-type">series</meta>'
                  f'<meta name="calibre:series" content="{escape(book.series)}"/>')
    description = f"<dc:description>{escape(book.summary)}</dc:description>" if book.summary else ""
    opf = f"""<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="uid">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:identifier id="uid">{uid}</dc:identifier><dc:title>{escape(book.title)}</dc:title>
<dc:creator>{escape(book.author)}</dc:creator><dc:language>en</dc:language>{description}
<meta property="dcterms:modified">2026-01-01T00:00:00Z</meta><meta name="cover" content="cover"/>{series}
</metadata>
<manifest>{''.join(manifest)}</manifest>
<spine>{''.join(spine)}</spine>
</package>
"""
    with zipfile.ZipFile(dest, "w") as out:
        out.writestr("mimetype", "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        out.writestr("META-INF/container.xml", f"""<?xml version="1.0"?><!-- {uid} -->
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>""", compress_type=zipfile.ZIP_DEFLATED)
        out.writestr("OEBPS/content.opf", opf, compress_type=zipfile.ZIP_DEFLATED)
        out.writestr("OEBPS/style.css", STYLE, compress_type=zipfile.ZIP_DEFLATED)
        out.writestr("OEBPS/nav.xhtml", f"""<?xml version="1.0" encoding="utf-8"?>
<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><head><title>Contents</title></head>
<body><nav epub:type="toc"><ol>{''.join(nav)}</ol></nav></body></html>""", compress_type=zipfile.ZIP_DEFLATED)
        for i, (title, text) in enumerate(chapters, 1):
            out.writestr(f"OEBPS/c{i}.xhtml", paragraphs_xhtml(title, text), compress_type=zipfile.ZIP_DEFLATED)
        out.writestr("OEBPS/cover.jpg", cover_jpeg(book, index), compress_type=zipfile.ZIP_STORED)


def write_dictionary(folder: Path) -> None:
    """A StarDict dictionary of DICTIONARY, plain text definitions."""
    import struct
    folder.mkdir(parents=True, exist_ok=True)
    index, definitions = bytearray(), bytearray()
    for word in sorted(DICTIONARY, key=lambda w: w.encode().lower()):
        definition = DICTIONARY[word].encode()
        index += word.encode() + b"\0" + struct.pack(">II", len(definitions), len(definition))
        definitions += definition
    (folder / "gallery.idx").write_bytes(index)
    (folder / "gallery.dict").write_bytes(definitions)
    (folder / "gallery.ifo").write_text(
        "StarDict's dict ifo file\nversion=2.4.2\nbookname=Pocket English\n"
        f"wordcount={len(DICTIONARY)}\nidxfilesize={len(index)}\nsametypesequence=m\n")
