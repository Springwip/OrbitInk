#!/usr/bin/env python3
"""Build the signed-catalog bundles of the hyphenation pack downloads.

Each builder returns (catalog, files): the catalog the firmware reads and the immutable
snapshots/<revision>/... files it names (packs, notices.json, sources.json and the
sources they point to). scripts/export_pages_language_assets.py writes them to the
GitHub Pages tree. Interface languages are built into the firmware and have no bundle.
"""
import hashlib
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]


def encode(value):
    return (json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(',', ':')) + '\n').encode()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def validate_companions(catalog, files):
    base = 'snapshots/' + catalog['revision'] + '/'
    for entry in catalog['entries']:
        selected = []
        for index in ('notices.json', 'sources.json'):
            data = files[base + index]
            if len(data) > 2097152:
                raise RuntimeError('companion index exceeds device limit')
            refs = json.loads(data)[catalog['kind']][entry['code']]['files']
            if not 0 < len(refs) <= 16:
                raise RuntimeError('invalid companion reference count')
            selected.extend(refs)
            for ref in refs:
                path = ref['path']
                if (not path.startswith(base + 'source/') or len(path.encode('ascii')) > 240
                        or any(part in ('', '.', '..') or part.endswith(('.', ' ')) for part in path.split('/'))):
                    raise RuntimeError('invalid companion path: ' + path)
                body = files[path]
                if not 0 < len(body) <= 2097152 or len(body) != ref['bytes'] or sha(body) != ref['sha256']:
                    raise RuntimeError('invalid companion file: ' + path)
        if sum(ref['bytes'] for ref in selected) > 8388608:
            raise RuntimeError('companion closure exceeds device limit')


def build_hyphenation(channel):
    # Separate content identity: firmware edits must not republish unchanged
    # dictionaries. Include the exact generator, tables and notices.
    from package_hyphenation import artifacts as hyphenation_artifacts, CODES, PACK_HEADER
    import zlib
    packed = hyphenation_artifacts(root)
    hfiles = {k.replace('hyphenation-sources/', 'source/hypher/'): v for k, v in packed.items()}
    for name in ('scripts/package_hyphenation.py', 'scripts/generate_hyphenation_trie.py'):
        hfiles['source/firmware/' + name] = (root / name).read_bytes()
    for code in CODES:
        name = f'lib/Epub/Epub/hyphenation/generated/hyph-{code}.trie.h'
        hfiles['source/firmware/' + name] = (root / name).read_bytes()
    hrevision = sha(b'crossink-hyphenation-v3\n' + encode({k: sha(v) for k, v in sorted(hfiles.items())}))[:40]
    hbase = f'snapshots/{hrevision}'
    hentries, hnotices, hsources = [], {}, {}
    def href(name):
        data = hfiles[name]
        return {'path': hbase + '/' + name, 'bytes': len(data), 'sha256': sha(data)}
    for code in CODES:
        name = f'.crossink/hyphenation/hyph-{code}.cphyph'
        data = hfiles[name]
        magic, fmt, lang, left, right, flags, reserved, offset, size, crc = PACK_HEADER.unpack_from(data)
        payload = data[PACK_HEADER.size:]
        if (magic != b'CPHY' or fmt != 1 or lang.decode() != code or flags or reserved
                or left != 2 or right != 2 or size != len(payload) or offset >= size
                or zlib.crc32(payload) != crc or len(data) > 262144):
            raise RuntimeError('invalid hyphenation pack: ' + code)
        hfiles['hyphenation/' + sha(data) + '.cphyph'] = data
        hentries.append({'code': code, 'bytes': len(data), 'sha256': sha(data)})
        pattern = 'source/hypher/patterns/hyph-' + ('de-1996' if code == 'de' else code) + '.tex'
        # The pattern's own license is authoritative, not Hypher's MIT license.
        hnotices[code] = {'license': 'See per-pattern terms', 'licenses': ['See per-pattern terms'],
            'licenseDeclaration': 'Original authorship and license terms are preserved in the included pattern source.',
            'files': [href(pattern),
            href('source/hypher/README.md'), href('source/hypher/LICENSE-MIT'),
            href('source/hypher/LICENSE-APACHE')]}
        hsources[code] = {'provenance': 'source-snapshot', 'files': [href(pattern),
            href(f'source/firmware/lib/Epub/Epub/hyphenation/generated/hyph-{code}.trie.h'),
            href('source/firmware/scripts/package_hyphenation.py'),
            href('source/firmware/scripts/generate_hyphenation_trie.py')]}
    hfiles['notices.json'] = encode({'hyphenation': hnotices})
    hfiles['sources.json'] = encode({'hyphenation': hsources})
    hfiles['snapshot.json'] = encode({'revision': hrevision, 'status': 'source-snapshot',
                                    'files': {hbase + '/' + k: sha(v) for k, v in hfiles.items()}})
    hcatalog = {'schema': 1, 'kind': 'hyphenation', 'channel': channel, 'revision': hrevision,
                'format': 1, 'requires': 0, 'notices': 'notices.json', 'sources': 'sources.json',
                'entries': sorted(hentries, key=lambda e: e['code'])}
    return hcatalog, {hbase + '/' + k: v for k, v in hfiles.items()}


def build_finnish_hyphenation(channel):
    # Finnish shipped in the SD ZIP before it became downloadable. Reuse its
    # pinned source/trie verification and exactly the same CPHY bytes.
    from package_hyphenation_sd import release_artifacts
    packed = release_artifacts(root)
    prefix = 'hyphenation-sources/extra/'
    source = 'source/hypher/'
    pattern = 'patterns/hyph-fi-x-school.tex'
    trie = 'tries/fi.bin'
    files = {source + name: packed[prefix + name] for name in
             (pattern, trie, 'packs.json', 'package_hyphenation_sd.py', 'package_hyphenation.py')}
    files.update({source + name: packed['hyphenation-sources/' + name]
                  for name in ('LICENSE-MIT', 'LICENSE-APACHE')})
    files[source + 'README.md'] = packed[prefix + 'README.md']
    payload = packed['.crossink/hyphenation/hyph-fi.cphyph']
    digest = sha(payload)
    files['hyphenation/' + digest + '.cphyph'] = payload
    revision = sha(b'crossink-hyphenation-fi-v1\n' + encode({k: sha(v) for k, v in sorted(files.items())}))[:40]
    base = 'snapshots/' + revision

    def ref(name):
        data = files[source + name]
        return {'path': base + '/' + source + name, 'bytes': len(data), 'sha256': sha(data)}

    files['notices.json'] = encode({'hyphenation': {'fi': {
        'license': 'See per-pattern terms', 'licenses': ['See per-pattern terms'],
        'licenseDeclaration': 'Original authorship and license terms are preserved in the included pattern source.',
        'files': [ref(name) for name in (pattern, 'README.md', 'LICENSE-MIT', 'LICENSE-APACHE')]}}})
    files['sources.json'] = encode({'hyphenation': {'fi': {
        'provenance': 'source-snapshot',
        'files': [ref(name) for name in (pattern, trie, 'packs.json', 'package_hyphenation_sd.py',
                                        'package_hyphenation.py')]}}})
    files['snapshot.json'] = encode({'revision': revision, 'status': 'source-snapshot',
                                     'files': {base + '/' + k: sha(v) for k, v in files.items()}})
    catalog = {'schema': 1, 'kind': 'hyphenation', 'channel': channel, 'revision': revision,
               'format': 1, 'requires': 0, 'notices': 'notices.json', 'sources': 'sources.json',
               'entries': [{'code': 'fi', 'bytes': len(payload), 'sha256': digest}]}
    return catalog, {base + '/' + k: v for k, v in files.items()}


def catalog_key(catalog):
    kind, channel = catalog.get('kind'), catalog.get('channel')
    if (kind != 'hyphenation' or channel not in ('stable', 'rc')
            or catalog.get('schema') != 1 or catalog.get('format') != 1 or catalog.get('requires') != 0
            or not re.fullmatch(r'[0-9a-f]{40}', catalog.get('revision', ''))):
        raise RuntimeError('invalid catalog identity')
    codes = {entry['code'] for entry in catalog['entries']}
    if codes == {'fi'} and len(catalog['entries']) == 1:
        return f'catalogs/{channel}/hyphenation/fi.json'
    from package_hyphenation import CODES
    if not codes <= set(CODES):
        raise RuntimeError('invalid legacy hyphenation catalog codes')
    return f'catalogs/{channel}/hyphenation.json'


def previous_entries(catalog, previous):
    if previous is None:
        return
    if catalog_key(previous) != catalog_key(catalog):
        raise RuntimeError('existing catalog has a different identity')
    prior = {entry['code']: entry for entry in previous['entries']}
    for entry in catalog['entries']:
        old = prior.get(entry['code'], {})
        value = old.get('sha256') if old.get('sha256') != entry['sha256'] else old.get('previous')
        if value:
            if not re.fullmatch(r'[0-9a-f]{64}', value) or value == entry['sha256']:
                raise RuntimeError('invalid previous checksum')
            entry['previous'] = value
