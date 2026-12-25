#!/usr/bin/env python3
"""Build the French dictionaries the reader downloads (DictionaryDownloadActivity).

  build_french_dictionary.py <folder> <output> [jobs]

<folder> holds the unpacked fr-fr StarDict of https://xxyzz.github.io/wiktionary_stardict/
(Wiktionnaire, CC BY-SA 4.0). Its definitions are 560 MB of page markup, more than a dictzip
file the reader opens can hold (8192 blocks), and one headword can have several entries. This
keeps the tags DictHtmlRenderer draws, joins the entries of a headword, and writes the offset
tables, so that the first lookup needs no indexing. Two archives come out, with the size and
SHA-256 to copy into DictionaryDownloadActivity.cpp:

  wiktionnaire-fr.zip        every entry
  wiktionnaire-fr-leger.zip  no proper nouns, examples, etymologies or related words

Needs lxml.
"""

from __future__ import annotations

import collections
import gzip
import hashlib
import re
import struct
import sys
import zipfile
import zlib
from multiprocessing import Pool
from pathlib import Path

from lxml import etree, html

from dictionary_tools import _build_oft

SNAPSHOT = "2026-12-01"
SOURCE_STEM = "fr-fr"
DICTZIP_BLOCK = 58315
MAX_BLOCKS = 8192  # DictZip.cpp, MAX_CHUNK_COUNT
KEPT_TAGS = {
    "h1": "h4", "h2": "h4", "h3": "h4", "h4": "h4", "h5": "h4", "h6": "h4", "p": "p", "b": "b", "strong": "b",
    "i": "i", "em": "i", "ol": "ol", "ul": "ul", "li": "li", "dl": "div", "dt": "div", "dd": "div", "div": "div",
    "table": "div", "tr": "div", "br": "br", "sup": "sup", "sub": "sub", "blockquote": "blockquote",
}
DROPPED_TAGS = {"img", "style", "script", "audio", "video", "math", "svg", "link", "meta", "figure"}
BLOCK_EDGE = re.compile(r" ?(</?(?:h4|p|ol|ul|li|div|blockquote)>) ?")
CREDIT = """Dictionnaire français pour OrbitInk

Source : Wiktionnaire (https://fr.wiktionary.org), instantané du {snapshot}.
Auteurs : les contributeurs du Wiktionnaire ; l'historique de chaque page cite les siens.
Conversion StarDict : xxyzz, https://github.com/xxyzz/wiktionary_stardict
Licence : Creative Commons Attribution - Partage dans les mêmes conditions 4.0 (CC BY-SA 4.0),
https://creativecommons.org/licenses/by-sa/4.0/deed.fr
Modifications pour OrbitInk : mise en forme simplifiée, liens et images retirés, articles de même
titre réunis{light}. Ce dictionnaire modifié est diffusé sous la même licence.
"""
LIGHT_CREDIT = ", noms propres, exemples, étymologies et sections annexes retirés"


def escape(text: str | None) -> str:
    return (text or "").replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def render(element: etree._Element, light: bool) -> str:
    if not isinstance(element.tag, str) or element.tag in DROPPED_TAGS:
        return ""
    if light and "example" in (element.get("class") or "").split():
        return ""
    text = escape(element.text) + "".join(render(child, light) + escape(child.tail) for child in element)
    tag = KEPT_TAGS.get(element.tag)
    if tag is None:
        return text
    if tag == "br":
        return "<br/>"
    return f"<{tag}>{text}</{tag}>" if text.strip() else ""


def simplify(markup: str, light: bool) -> str:
    root = html.fragment_fromstring(markup, create_parent="div")
    if light:
        # Everything after the numbered definitions sits in nested sections.
        for section in list(root.iter("section")):
            if section.get("class") == "mw-parser-output":
                continue
            if section.tail:
                section.clear()
            elif section.getparent() is not None:
                section.getparent().remove(section)
    text = BLOCK_EDGE.sub(r"\1", re.sub(r"[ \t\r\n]+", " ", render(root, light)))
    return re.sub(r"^<div>|</div>$", "", text)


def stardict_key(word: bytes) -> tuple[bytes, bytes]:
    return bytes(c + 32 if 65 <= c <= 90 else c for c in word), word


def read_records(path: Path, number_format: str) -> list[tuple]:
    data, at, records, size = path.read_bytes(), 0, [], struct.calcsize(number_format)
    while at < len(data):
        end = data.index(0, at)
        records.append((data[at:end], *struct.unpack_from(number_format, data, end + 1)))
        at = end + 1 + size
    return records


def dictzip(data: bytes) -> bytes:
    stream = zlib.compressobj(9, zlib.DEFLATED, -15)
    blocks = [stream.compress(data[i:i + DICTZIP_BLOCK]) + stream.flush(zlib.Z_FULL_FLUSH)
              for i in range(0, len(data), DICTZIP_BLOCK)]
    if len(blocks) > MAX_BLOCKS:
        raise SystemExit(f"{len(blocks)} blocks: the reader opens {MAX_BLOCKS} at most")
    table = struct.pack("<HHH", 1, DICTZIP_BLOCK, len(blocks)) + b"".join(struct.pack("<H", len(b)) for b in blocks)
    extra = b"RA" + struct.pack("<H", len(table)) + table
    return (b"\x1f\x8b\x08\x04" + bytes(4) + b"\x02\x03" + struct.pack("<H", len(extra)) + extra + b"".join(blocks)
            + stream.flush() + struct.pack("<II", zlib.crc32(data), len(data) & 0xFFFFFFFF))


definitions = b""


def load_definitions(folder: Path) -> None:
    global definitions
    definitions = gzip.open(folder / f"{SOURCE_STEM}.dict.dz").read()


def simplify_batch(batch: list[list[tuple[int, int]]]) -> list[tuple[bytes, bytes]]:
    result = []
    for places in batch:
        entries = [definitions[offset:offset + size].decode() for offset, size in places]
        result.append(tuple("".join(simplify(e, light) for e in entries).encode() for light in (False, True)))
    return result


def write_archive(output: Path, name: str, title: str, words: list[bytes], texts: list[bytes],
                  forms: list[tuple[bytes, int]], light: bool) -> None:
    kept_numbers = [n for n, word in enumerate(words) if texts[n] and not (light and word.decode()[0].isupper())]
    body, spans = bytearray(), {}
    for number in kept_numbers:
        spans[number] = (len(body), len(texts[number]))
        body += texts[number]
    # The reader matches headwords without case before it looks at the forms: "maisons" would open
    # the town of Maisons. Such a form becomes a headword that shares the text of its first lemma.
    spellings = {words[n] for n in kept_numbers}
    folded = {stardict_key(word)[0] for word in spellings}
    shared = {}
    for form, number in sorted(forms):
        if number in spans and form not in spellings and stardict_key(form)[0] in folded:
            shared.setdefault(form, number)
    entries = [(words[n], n, True) for n in kept_numbers] + [(form, n, False) for form, n in shared.items()]
    index, numbers = bytearray(), {}
    for position, (word, number, own) in enumerate(sorted(entries, key=lambda e: stardict_key(e[0]))):
        if own:
            numbers[number] = position
        index += word + b"\0" + struct.pack(">II", *spans[number])
    kept = sorted({(form, numbers[n]) for form, n in forms if n in numbers}, key=lambda f: (*stardict_key(f[0]), f[1]))
    synonyms = b"".join(form + b"\0" + struct.pack(">I", n) for form, n in kept)
    info = (f"StarDict's dict ifo file\nversion=3.0.0\nbookname={title}\nwordcount={len(entries)}\n"
            f"synwordcount={len(kept)}\nidxfilesize={len(index)}\nidxoffsetbits=32\n"
            "author=Wiktionnaire (fr.wiktionary.org), xxyzz\nwebsite=https://fr.wiktionary.org\n"
            f"description=Wiktionnaire {SNAPSHOT}, CC BY-SA 4.0, simplified for OrbitInk\n"
            "date=2026-12-15\nsametypesequence=h\nlang=fr-fr\n")
    files = {".ifo": info.encode(), ".txt": CREDIT.format(snapshot=SNAPSHOT, light=LIGHT_CREDIT if light else "").encode(),
             ".idx.oft": _build_oft(bytes(index), 8), ".syn.oft": _build_oft(synonyms, 4), ".idx": bytes(index),
             ".syn": synonyms, ".dict.dz": dictzip(bytes(body))}
    path = output / f"{name}.zip"
    with zipfile.ZipFile(path, "w") as archive:
        for extension, data in files.items():
            entry = zipfile.ZipInfo(f"{name}/{name}{extension}", (2026, 12, 25, 0, 0, 0))
            entry.create_system, entry.external_attr = 3, 0o644 << 16
            entry.compress_type = zipfile.ZIP_STORED if extension == ".dict.dz" else zipfile.ZIP_DEFLATED
            archive.writestr(entry, data, compresslevel=9)
    data = path.read_bytes()
    print(f"{path.name}: {len(numbers)} entries, {len(shared)} shared, {len(kept)} forms, {len(data)} bytes, "
          f"sha256 {hashlib.sha256(data).hexdigest()}", flush=True)


def main() -> int:
    if len(sys.argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        return 2
    folder, output, jobs = Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) == 4 else 4
    output.mkdir(parents=True, exist_ok=True)
    source = read_records(folder / f"{SOURCE_STEM}.idx", ">II")
    places = collections.defaultdict(list)
    for word, offset, size in source:
        places[word].append((offset, size))
    words = sorted(places, key=stardict_key)
    rank = {word: number for number, word in enumerate(words)}
    forms = [(form, rank[source[n][0]]) for form, n in read_records(folder / f"{SOURCE_STEM}.syn", ">I")]
    ordered = [places[word] for word in words]
    batches = [ordered[i:i + 1000] for i in range(0, len(ordered), 1000)]
    with Pool(jobs, load_definitions, (folder,)) as pool:
        texts = [text for batch in pool.imap(simplify_batch, batches) for text in batch]
    write_archive(output, "wiktionnaire-fr", "Wiktionnaire", words, [t[0] for t in texts], forms, light=False)
    write_archive(output, "wiktionnaire-fr-leger", "Wiktionnaire léger", words, [t[1] for t in texts], forms, light=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
