"""Embed generated outline files only for opted-in S3 environments.

Built-in faces are stored as raw deflate streams (lossless, zlib level 9) and
inflated into PSRAM when the family is first used (lib/ScalableFont/
ScalableBuiltins.cpp). Each face carries its inflated size and an FNV-1a hash
so a damaged stream falls back to the UI recovery font instead of being used.
"""
from pathlib import Path
import hashlib
import zlib


def fnv1a32(data):
    value = 0x811C9DC5
    for byte in data:
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    return value


def deflate(data):
    compressor = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    return compressor.compress(data) + compressor.flush()

def embed(lines, name, data):
    packed = deflate(data)
    assert zlib.decompress(packed, -15) == data
    lines.append(f'static constexpr uint32_t {name}Bytes = {len(data)}u;')
    lines.append(f'static constexpr uint32_t {name}Hash = 0x{fnv1a32(data):08x}u;')
    lines.append(f'alignas(4) static const uint8_t {name}Deflate[] = {{')
    lines.extend(','.join(f'0x{b:02x}' for b in packed[i:i+24])+',' for i in range(0,len(packed),24))
    lines.append('};')


def write(output, lines):
    content = '\n'.join(lines) + '\n'
    if not output.exists() or output.read_text() != content:
        output.write_text(content)


def generate_interface(root):
    """The Metalio E-Ink 4 Plus interface outlines, linked by src/UiFonts.cpp only."""
    lines = ['#pragma once', '#include <cstdint>']
    for face in sorted((root / 'lib/EpdFont/scalableFonts/interface').glob('*.ttf')):
        embed(lines, f'interface_{face.stem}', face.read_bytes())
    write(root / 'lib/ScalableFont/InterfaceAssets.generated.h', lines)


def generate(root):
    generate_interface(root)
    source = root / 'lib/EpdFont/scalableFonts'
    output = root / 'lib/ScalableFont/ScalableAssets.generated.h'
    lines = ['#pragma once', '#include <cstdint>']
    identity = hashlib.sha256()
    for entry in (source/'manifest.txt').read_text().splitlines():
        # "sd:" faces ship in the Bitter SD pack (scripts/build_bitter_pack.py),
        # not in flash. They stay in the identity so Lexend Deca keeps the cache
        # IDs of firmware that embedded both families.
        on_sd = entry.startswith('sd:')
        filename = entry[3:] if on_sd else entry
        data = (source/filename).read_bytes()
        identity.update(filename.encode()); identity.update(data)
        if on_sd:
            continue
        name = Path(filename).stem
        embed(lines, name, data)
    lines.append(f'static constexpr uint32_t OutlineFingerprint = 0x{identity.hexdigest()[:8]}u;')
    write(output, lines)

try:
    Import('env')
except NameError:
    generate(Path(__file__).resolve().parents[1])
else:
    generate(Path(env.subst('$PROJECT_DIR')))
