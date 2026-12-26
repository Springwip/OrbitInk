#!/usr/bin/env python3
"""Build the interface languages the reader downloads.

  build_languages.py <output>    make <code>.lang and languages.json, the list the reader shows
  build_languages.py --accept    after updating every translation: they match today's English

<output> is the languages/ folder of OrbitInk-Assets; put what changed online in one commit. The
sources are lib/I18n/downloadable/*.yaml. Each text of a file is tied to its key and English text
(gen_i18n.text_id): one that a firmware words differently shows there in English. So a text whose
English changed since its translation is left out, and the texts of the file already in <output>
that this version no longer has stay for the older firmwares. I18n::usePack() reads the format.
"""
import hashlib
import json
from pathlib import Path
import struct
import sys

import gen_i18n

ROOT = Path(__file__).resolve().parents[1]
ENGLISH = ROOT / "lib/I18n/translations/english.yaml"
SOURCES = ROOT / "lib/I18n/downloadable"
# The id each English text had when it was translated, the same for every language.
TRANSLATED_FROM = SOURCES / "translated-from.json"
HEADER = struct.Struct("<8sIIII")
MAGIC, VERSION = b"ORBILANG", 1
MAX_TEXT_BYTES = 0xFFFF


def read_english():
    """The id of each text of this version."""
    english = gen_i18n.parse_yaml_file(str(ENGLISH))
    return {key: gen_i18n.text_id(key, gen_i18n.display_text(value))
            for key, value in english.items() if key.startswith("STR_")}


def current_keys(ids):
    """The texts whose English has not changed since they were translated."""
    accepted = json.loads(TRANSLATED_FROM.read_text(encoding="utf-8"))
    return {key for key, value in ids.items() if accepted.get(key) == f"{value:08x}"}


def pack(texts):
    """The file for {id: text}."""
    blob, offsets = bytearray(), []
    ids = sorted(texts)
    for value in ids:
        offsets.append(len(blob))
        blob += texts[value].encode("utf-8") + b"\0"
    if len(blob) > MAX_TEXT_BYTES:
        raise ValueError(f"{len(blob)} bytes of text, the limit is {MAX_TEXT_BYTES}")
    body = struct.pack(f"<{len(ids)}I{len(ids)}H", *ids, *offsets) + blob
    return HEADER.pack(MAGIC, VERSION, len(ids), len(blob), gen_i18n.fnv1a(body)) + body


def unpack(data):
    magic, version, count, _, digest = HEADER.unpack_from(data)
    body = data[HEADER.size:]
    if magic != MAGIC or version != VERSION or digest != gen_i18n.fnv1a(body):
        raise ValueError("damaged language file")
    values = struct.unpack_from(f"<{count}I{count}H", body)
    blob = body[count * 6:]
    return {value: blob[offset:blob.index(b"\0", offset)].decode("utf-8")
            for value, offset in zip(values[:count], values[count:])}


def build(output):
    ids = read_english()
    current = current_keys(ids)
    rows = []
    for source in SOURCES.glob("*.yaml"):
        data = gen_i18n.parse_yaml_file(str(source))
        name = data["_language_code"].lower()
        texts = {ids[key]: gen_i18n.display_text(value) for key, value in data.items() if key in current}
        path = output / f"{name}.lang"
        older = {}
        if path.exists():
            older = {value: text for value, text in unpack(path.read_bytes()).items()
                     if value not in texts and value not in ids.values()}
        packed = pack(older | texts)
        path.write_bytes(packed)
        rows.append({"name": name, "label": data["_language_name"], "size": len(packed),
                     "sha256": hashlib.sha256(packed).hexdigest()})
        print(f"{path}: {len(texts)} texts, {len(older)} kept for older versions, {len(packed)} bytes")
    rows.sort(key=lambda row: row["label"])
    (output / "languages.json").write_text(
        json.dumps({"version": 1, "languages": rows}, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    if sys.argv[1] == "--accept":
        accepted = {key: f"{value:08x}" for key, value in read_english().items()}
        TRANSLATED_FROM.write_text(json.dumps(accepted, indent=0, sort_keys=True) + "\n", encoding="utf-8")
        return
    output = Path(sys.argv[1])
    output.mkdir(parents=True, exist_ok=True)
    build(output)


if __name__ == "__main__":
    main()
