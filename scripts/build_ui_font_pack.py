"""Deflate the built-in UI font bitmaps (lossless, zlib level 9).

The firmware keeps each face's glyph tables, intervals and kerning as they are,
but stores its bitmap array as a raw deflate stream. src/UiFonts.cpp inflates
every face into PSRAM once, before the first draw, and checks it against the
FNV-1a hash written here. Input: the committed lib/EpdFont/builtinFonts/inter_*.h
and instrument_*.h faces (made by convert-builtin-fonts.sh). Output: lib/EpdFont/UiFontPack.generated.h.
"""
from pathlib import Path
import re
import tempfile
import zlib

BITMAPS = re.compile(r"static const uint8_t (\w+)Bitmaps\[(\d+)\] = \{(.*?)\};", re.DOTALL)
BYTE = re.compile(r"0x[0-9A-Fa-f]{2}")


def fnv1a32(data):
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def deflate(data):
    compressor = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    return compressor.compress(data) + compressor.flush()


def generate(root):
    folder = root / "lib/EpdFont/builtinFonts"
    faces = sorted([*folder.glob("inter_*.h"), *folder.glob("instrument_*.h")])
    output = root / "lib/EpdFont/UiFontPack.generated.h"
    lines = ["#pragma once", "#include <cstdint>", ""]
    for face in faces:
        match = BITMAPS.search(face.read_text(encoding="utf-8"))
        if not match:
            raise SystemExit(f"{face}: no bitmap array")
        name, declared, body = match.group(1), int(match.group(2)), match.group(3)
        data = bytes(int(b, 16) for b in BYTE.findall(body))
        if len(data) != declared:
            raise SystemExit(f"{face}: {len(data)} bitmap bytes, {declared} declared")
        packed = deflate(data)
        assert zlib.decompress(packed, -15) == data
        lines.append(f"static constexpr uint32_t {name}BitmapBytes = {len(data)}u;")
        lines.append(f"static constexpr uint32_t {name}BitmapHash = 0x{fnv1a32(data):08x}u;")
        lines.append(f"alignas(4) static const uint8_t {name}BitmapDeflate[] = {{")
        lines.extend(",".join(f"0x{b:02x}" for b in packed[i:i + 24]) + "," for i in range(0, len(packed), 24))
        lines.append("};")
    content = "\n".join(lines) + "\n"
    if not output.exists() or output.read_text(encoding="utf-8") != content:
        with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=output.parent, delete=False) as tmp:
            tmp.write(content)
        Path(tmp.name).replace(output)


try:
    Import("env")  # noqa: F821
except NameError:
    generate(Path(__file__).resolve().parents[1])
else:
    generate(Path(env.subst("$PROJECT_DIR")))  # noqa: F821
