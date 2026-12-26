#!/usr/bin/env python3
"""Export this fork's hyphenation pack downloads into a static site tree.

The release workflow runs this against a checkout of OrbitInk-Assets, whose hyphenation/ folder
GitHub Pages serves at the firmware's ASSET_DOWNLOAD_BASE_URL. It writes the paths the firmware
requests: immutable snapshots/<revision>/... files (scripts/hyphenation_assets.py), then
the catalogs that point at them. Snapshots are only ever added, so firmware built from an
older commit keeps finding the files its catalog names. Interface languages are built
into the firmware and are not exported.

Each catalog is signed in an envelope served beside it, "<catalog>.json.sig", in the format
src/network/AssetCatalogSignature.h describes. The firmware refuses an unsigned catalog.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys

import hyphenation_assets as publisher

CATALOG_LIMITS = {'hyphenation': 9}
SIGNATURE_HEADER = b'CrossInk signed asset catalog 1\n'
SIGNATURE_SUFFIX = '.sig'
FIRMWARE_KEY_SOURCE = Path(publisher.root) / 'src/network/AssetCatalogSignature.cpp'


def firmware_public_key():
    """The catalog key the firmware trusts: ORBITINK_ASSET_CATALOG_KEY when set, else the built-in one."""
    override = os.environ.get('ORBITINK_ASSET_CATALOG_KEY')
    if override:
        return override
    match = re.search(r'#define ASSET_CATALOG_PUBLIC_KEY((?:\s*\\?\s*"[0-9a-f]*")+)', FIRMWARE_KEY_SOURCE.read_text())
    if not match:
        raise RuntimeError('cannot find ASSET_CATALOG_PUBLIC_KEY in ' + str(FIRMWARE_KEY_SOURCE))
    return ''.join(re.findall(r'"([0-9a-f]*)"', match.group(1)))


def public_key_hex(key_path):
    der = subprocess.run(['openssl', 'ec', '-in', str(key_path), '-pubout', '-conv_form', 'uncompressed',
                          '-outform', 'DER'], capture_output=True, check=True).stdout
    return der[-65:].hex()


def envelope(kind, catalog_bytes, notices_bytes, sources_bytes, key_path):
    """Sign one catalog and its snapshot's two indexes; the bytes of its .sig file."""
    message = b''.join([
        SIGNATURE_HEADER,
        f'kind={kind}\n'.encode(),
        f'catalog={publisher.sha(catalog_bytes)}\n'.encode(),
        f'notices={publisher.sha(notices_bytes)}\n'.encode(),
        f'sources={publisher.sha(sources_bytes)}\n'.encode(),
    ])
    der = subprocess.run(['openssl', 'dgst', '-sha256', '-sign', str(key_path)], input=message,
                         capture_output=True, check=True).stdout
    return message + b'signature=' + der.hex().encode() + b'\n'


def signatures(bundles, catalogs, key_path):
    """Return the "<catalog>.sig" envelope for every catalog plan() returned."""
    envelopes = {}
    for catalog, payloads in bundles:
        key = publisher.catalog_key(catalog)
        prefix = f"snapshots/{catalog['revision']}/"
        envelopes[key + SIGNATURE_SUFFIX] = envelope(catalog['kind'], catalogs[key],
                                                     payloads[prefix + catalog['notices']],
                                                     payloads[prefix + catalog['sources']], key_path)
    return envelopes


def read_catalog(path, key):
    if not path.exists():
        return None
    value = json.loads(path.read_bytes())
    if not isinstance(value, dict) or publisher.catalog_key(value) != key:
        raise RuntimeError('existing catalog has the wrong identity: ' + key)
    return value


def plan(output, bundles):
    """Validate every bundle and return the files to write, catalogs last."""
    files, catalogs = {}, {}
    for catalog, payloads in bundles:
        publisher.validate_companions(catalog, payloads)
        key = publisher.catalog_key(catalog)
        # Keep the old checksum so readers holding the previous pack see an update.
        publisher.previous_entries(catalog, read_catalog(output / key, key))
        data = publisher.encode(catalog)
        if not 0 < len(catalog['entries']) <= CATALOG_LIMITS[catalog['kind']] or len(data) > 8192:
            raise RuntimeError(catalog['kind'] + ' catalog exceeds device limits')
        for name, body in payloads.items():
            existing = output / name
            if existing.exists() and existing.read_bytes() != body:
                raise RuntimeError('immutable snapshot collision: ' + name)
        files.update(payloads)
        catalogs[key] = data
    return files, catalogs


def write(output, files):
    for name, data in files.items():
        path = output / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--output', required=True, type=Path, help='hyphenation/ directory of the OrbitInk-Assets checkout')
    parser.add_argument('--channel', required=True, choices=['stable', 'rc'],
                        help='Catalog channel the firmware reads: rc only for versions ending in -RC')
    parser.add_argument('--signing-key', required=True, type=Path,
                        help='PEM P-256 private key matching the firmware catalog key')
    args = parser.parse_args()
    # A catalog signed with any other key would be refused by every reader.
    if public_key_hex(args.signing_key) != firmware_public_key():
        raise RuntimeError('the signing key does not match the firmware catalog key')
    # Finnish hyphenation has its own catalog, so firmware older than CrossInk v2.0.0 keeps
    # reading the nine-entry one.
    bundles = [publisher.build_hyphenation(args.channel), publisher.build_finnish_hyphenation(args.channel)]
    files, catalogs = plan(args.output, bundles)
    envelopes = signatures(bundles, catalogs, args.signing_key)
    new = sum(1 for name in files if not (args.output / name).exists())
    write(args.output, files)
    write(args.output, catalogs)
    write(args.output, envelopes)
    for key in catalogs:
        print('Catalog ' + key)
    print(f'Exported {len(files)} snapshot files ({new} new) and {len(catalogs)} catalogs to {args.output}')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        sys.exit(f'Error: {exc}')
