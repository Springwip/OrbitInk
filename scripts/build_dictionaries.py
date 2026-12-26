#!/usr/bin/env python3
"""Build the dictionaries the reader downloads.

  build_dictionaries.py <folder> <output> [jobs]

<folder> holds one unpacked StarDict of https://xxyzz.github.io/wiktionary_stardict/ (Wiktionary,
CC BY-SA 4.0): fr-fr, pt-pt, en-en, pt-fr or en-fr. Their definitions are page markup, up to 980 MB
where a dictzip file the reader opens holds 8192 blocks, and one headword can have several entries.
This keeps the tags DictHtmlRenderer draws, joins the entries of a headword, and writes the offset
tables, so that the first lookup needs no indexing. Every archive of EDITIONS made from that source
comes out, with its line in <output>/dictionaries.json, the list the reader shows. Put both online in
the dictionaries/ folder of OrbitInk-Assets, in one commit.

Needs lxml.
"""

from __future__ import annotations

import collections
import gzip
import hashlib
import json
import re
import struct
import sys
import zipfile
import zlib
from multiprocessing import Pool
from pathlib import Path
from typing import NamedTuple

from lxml import etree, html

from dictionary_tools import _build_oft

SNAPSHOT = "2026-12-01"
DICTZIP_BLOCK = 58315
MAX_BLOCKS = 8192  # DictZip.cpp, MAX_CHUNK_COUNT
MAX_LEMMAS = 4
KEPT_TAGS = {
    "h1": "h4", "h2": "h4", "h3": "h4", "h4": "h4", "h5": "h4", "h6": "h4", "p": "p", "b": "b", "strong": "b",
    "i": "i", "em": "i", "ol": "ol", "ul": "ul", "li": "li", "dl": "div", "dt": "div", "dd": "div", "div": "div",
    "table": "div", "tr": "div", "br": "br", "sup": "sup", "sub": "sub", "blockquote": "blockquote",
}
DROPPED_TAGS = {"img", "style", "script", "audio", "video", "math", "svg", "link", "meta", "figure"}
BLOCK_EDGE = re.compile(r" ?(</?(?:h4|p|ol|ul|li|div|blockquote)>) ?")
FRENCH_CREDIT = """Dictionnaire {name} pour OrbitInk

Source : Wiktionnaire (https://fr.wiktionary.org), instantané du {snapshot}.
Auteurs : les contributeurs du Wiktionnaire ; l'historique de chaque page cite les siens.
Conversion StarDict : xxyzz, https://github.com/xxyzz/wiktionary_stardict
Licence : Creative Commons Attribution - Partage dans les mêmes conditions 4.0 (CC BY-SA 4.0),
https://creativecommons.org/licenses/by-sa/4.0/deed.fr
Modifications pour OrbitInk : mise en forme simplifiée, liens et images retirés, articles de même
titre réunis{removed}. Ce dictionnaire modifié est diffusé sous la même licence.
"""
PORTUGUESE_CREDIT = """Dicionário {name} para o OrbitInk

Fonte: Wikcionário (https://pt.wiktionary.org), versão de {snapshot}.
Autores: os contribuidores do Wikcionário; o histórico de cada página cita os seus.
Conversão StarDict: xxyzz, https://github.com/xxyzz/wiktionary_stardict
Licença: Creative Commons Atribuição-CompartilhaIgual 4.0 (CC BY-SA 4.0),
https://creativecommons.org/licenses/by-sa/4.0/deed.pt
Alterações para o OrbitInk: formatação simplificada, ligações e imagens retiradas, artigos com o
mesmo título reunidos{removed}. Este dicionário modificado é distribuído sob a mesma licença.
"""
ENGLISH_CREDIT = """{name} dictionary for OrbitInk

Source: Wiktionary (https://en.wiktionary.org), snapshot of {snapshot}.
Authors: the contributors to Wiktionary; the history of each page names its own.
StarDict conversion: xxyzz, https://github.com/xxyzz/wiktionary_stardict
License: Creative Commons Attribution-ShareAlike 4.0 (CC BY-SA 4.0),
https://creativecommons.org/licenses/by-sa/4.0/
Changes for OrbitInk: simpler layout, links and images removed, entries with the same title
joined{removed}. This modified dictionary is distributed under the same license.
"""


class Edition(NamedTuple):
    archive: str  # also the folder on the card, which is the name the reader shows
    title: str
    label: str  # in the list of the reader
    source: str  # <headwords>-<definitions>
    site: str
    credit: str
    credit_name: str
    removed: str = ""  # what the credit says was left out
    light: bool = False  # no examples and no section after the numbered definitions
    dropped_tags: tuple[str, ...] = ()
    see: str = ""  # points a headword that is also a form to its lemma: "went" is an entry of its own
    proper_nouns: bool = True


EDITIONS = (
    Edition("wiktionnaire-fr", "Wiktionnaire", "Français", "fr-fr", "Wiktionnaire", FRENCH_CREDIT, "français"),
    Edition("wiktionnaire-fr-leger", "Wiktionnaire léger", "Français léger", "fr-fr", "Wiktionnaire", FRENCH_CREDIT,
            "français", ", noms propres, exemples, étymologies et sections annexes retirés", light=True, proper_nouns=False),
    Edition("wikcionario-pt", "Wikcionário", "Português", "pt-pt", "Wikcionário", PORTUGUESE_CREDIT, "português",
            see="Ver"),
    Edition("wiktionary-en", "Wiktionary", "English", "en-en", "Wiktionary", ENGLISH_CREDIT, "English",
            ", pronunciations, examples, etymologies and related words removed", light=True,
            # Its pronunciations, examples and quotations are such lists; the definitions are an "ol".
            dropped_tags=("ul", "dl"), see="See"),
    Edition("wiktionnaire-pt-fr", "Wiktionnaire portugais-français", "Português-français", "pt-fr", "Wiktionnaire",
            FRENCH_CREDIT, "portugais-français", see="Voir"),
    Edition("wiktionnaire-en-fr", "Wiktionnaire anglais-français", "English-français", "en-fr", "Wiktionnaire",
            FRENCH_CREDIT, "anglais-français", see="Voir"),
)


def escape(text: str | None) -> str:
    return (text or "").replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def render(element: etree._Element, edition: Edition) -> str:
    if not isinstance(element.tag, str) or element.tag in DROPPED_TAGS or element.tag in edition.dropped_tags:
        return ""
    if edition.light and "example" in (element.get("class") or "").split():
        return ""
    text = escape(element.text) + "".join(render(child, edition) + escape(child.tail) for child in element)
    tag = KEPT_TAGS.get(element.tag)
    if tag is None:
        return text
    if tag == "br":
        return "<br/>"
    return f"<{tag}>{text}</{tag}>" if text.strip() else ""


def simplify(markup: str, edition: Edition) -> str:
    root = html.fragment_fromstring(markup, create_parent="div")
    if edition.light:
        # Everything after the numbered definitions sits in nested sections.
        for section in list(root.iter("section")):
            if section.get("class") == "mw-parser-output":
                continue
            if section.tail:
                section.clear()
            elif section.getparent() is not None:
                section.getparent().remove(section)
    text = BLOCK_EDGE.sub(r"\1", re.sub(r"[ \t\r\n]+", " ", render(root, edition)))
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
editions: list[Edition] = []


def load_definitions(folder: Path) -> None:
    global definitions, editions
    definitions = gzip.open(folder / f"{folder.name}.dict.dz").read()
    editions = [edition for edition in EDITIONS if edition.source == folder.name]


def simplify_batch(batch: list[list[tuple[int, int]]]) -> list[tuple[bytes, ...]]:
    result = []
    for places in batch:
        entries = [definitions[offset:offset + size].decode() for offset, size in places]
        result.append(tuple("".join(simplify(e, edition) for e in entries).encode() for edition in editions))
    return result


def add_lemmas(see: str, words: list[bytes], texts: list[bytes], kept: set[int],
               forms: list[tuple[bytes, int]]) -> list[bytes]:
    """The reader opens a headword before it looks at the forms, so its text starts with its lemmas.
    Wiktionary also links lemmas back to a form ("fazer" to "faria"): the lemma is the one with more
    forms. A long list is a function word's odd links, not its lemmas."""
    sizes = collections.Counter(lemma for _, lemma in forms)
    numbers = {words[n]: n for n in kept}
    lemmas = collections.defaultdict(list)
    for form, lemma in sorted(forms):
        number = numbers.get(form)
        if number is None or lemma not in kept or sizes[lemma] <= sizes[number]:
            continue
        if lemma not in lemmas[number]:
            lemmas[number].append(lemma)
    texts = list(texts)
    for number, found in lemmas.items():
        if len(found) > MAX_LEMMAS:
            continue
        names = ", ".join(f"<b>{escape(words[n].decode())}</b>" for n in found)
        texts[number] = f"<p>{see} {names}</p>".encode() + texts[number]
    return texts


def write_archive(output: Path, edition: Edition, words: list[bytes], texts: list[bytes],
                  forms: list[tuple[bytes, int]]) -> None:
    kept_numbers = [n for n, word in enumerate(words)
                    if texts[n] and (edition.proper_nouns or not word.decode()[0].isupper())]
    if edition.see:
        texts = add_lemmas(edition.see, words, texts, set(kept_numbers), forms)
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
    host = f"{edition.source.split('-')[1]}.wiktionary.org"
    info = (f"StarDict's dict ifo file\nversion=3.0.0\nbookname={edition.title}\nwordcount={len(entries)}\n"
            f"synwordcount={len(kept)}\nidxfilesize={len(index)}\nidxoffsetbits=32\n"
            f"author={edition.site} ({host}), xxyzz\nwebsite=https://{host}\n"
            f"description={edition.site} {SNAPSHOT}, CC BY-SA 4.0, simplified for OrbitInk\n"
            f"date=2026-12-15\nsametypesequence=h\nlang={edition.source}\n")
    credit = edition.credit.format(name=edition.credit_name, snapshot=SNAPSHOT, removed=edition.removed)
    files = {".ifo": info.encode(), ".txt": credit.encode(),
             ".idx.oft": _build_oft(bytes(index), 8), ".syn.oft": _build_oft(synonyms, 4), ".idx": bytes(index),
             ".syn": synonyms, ".dict.dz": dictzip(bytes(body))}
    name = edition.archive
    path = output / f"{name}.zip"
    with zipfile.ZipFile(path, "w") as archive:
        for extension, data in files.items():
            entry = zipfile.ZipInfo(f"{name}/{name}{extension}", (2026, 12, 25, 0, 0, 0))
            entry.create_system, entry.external_attr = 3, 0o644 << 16
            entry.compress_type = zipfile.ZIP_STORED if extension == ".dict.dz" else zipfile.ZIP_DEFLATED
            archive.writestr(entry, data, compresslevel=9)
    data = path.read_bytes()
    list_archive(output / "dictionaries.json", edition, data)
    print(f"{path.name}: {len(numbers)} entries, {len(shared)} shared, {len(kept)} forms, {len(data)} bytes, "
          f"sha256 {hashlib.sha256(data).hexdigest()}", flush=True)


def list_archive(path: Path, edition: Edition, data: bytes) -> None:
    """Write the archive's line, and keep the others (DictionaryCatalog.h reads them all)."""
    rows = json.loads(path.read_text())["dictionaries"] if path.exists() else []
    line = {"name": edition.archive, "label": edition.label, "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest()}
    order = {e.archive: number for number, e in enumerate(EDITIONS)}
    rows = [row for row in rows if row["name"] != edition.archive] + [line]
    rows.sort(key=lambda row: order.get(row["name"], len(order)))
    path.write_text(json.dumps({"version": 1, "dictionaries": rows}, indent=1, ensure_ascii=False) + "\n")


def main() -> int:
    if len(sys.argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        return 2
    folder, output, jobs = Path(sys.argv[1]).resolve(), Path(sys.argv[2]), int(sys.argv[3]) if len(sys.argv) == 4 else 4
    output.mkdir(parents=True, exist_ok=True)
    kept_editions = [edition for edition in EDITIONS if edition.source == folder.name]
    if not kept_editions:
        raise SystemExit(f"{folder.name}: no edition is made from this source")
    source = read_records(folder / f"{folder.name}.idx", ">II")
    places = collections.defaultdict(list)
    for word, offset, size in source:
        places[word].append((offset, size))
    words = sorted(places, key=stardict_key)
    rank = {word: number for number, word in enumerate(words)}
    forms = [(form, rank[source[n][0]]) for form, n in read_records(folder / f"{folder.name}.syn", ">I")]
    ordered = [places[word] for word in words]
    batches = [ordered[i:i + 1000] for i in range(0, len(ordered), 1000)]
    with Pool(jobs, load_definitions, (folder,)) as pool:
        texts = [text for batch in pool.imap(simplify_batch, batches) for text in batch]
    for number, edition in enumerate(kept_editions):
        write_archive(output, edition, words, [text[number] for text in texts], forms)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
