#!/usr/bin/env python3
"""Check over WebDAV, in the simulator, that a book keeps its name whatever characters it holds.

The paths are encoded and decoded here as RFC 3986 and RFC 4918 define them: "+" is a plus, not a
space. Each name is uploaded, listed, renamed, downloaded and deleted.
"""
import argparse
import xml.etree.ElementTree as ET
from http.client import HTTPConnection
from urllib.parse import quote, unquote, urlsplit

from test_rotate_shortcuts import ROOT, run_simulator

NAMES = ['C++ en 21 jours.epub', 'A & B.epub', "L'été à 100%.epub", 'n° 5 #2.epub', '日本語.epub', 'a=b;c,d@e.epub',
         'e\u0301 décomposé.epub', '[x] (y) {z}.epub']


def check(base_url):
    def ask(method, path, body=None, headers=None, encode=quote):
        connection = HTTPConnection(urlsplit(base_url).netloc, timeout=10)
        connection.request(method, encode(path), body, headers or {})
        response = connection.getresponse()
        content = response.read()
        connection.close()
        return response.status, content

    def listed(folder):
        status, body = ask('PROPFIND', folder, headers={'Depth': '1'})
        assert status == 207, status
        return {unquote(href.text) for href in ET.fromstring(body).iter('{DAV:}href')}

    # A client may also send "+" and the other characters a path allows without escaping them.
    loose = lambda path: quote(path, safe="/+&=;,@'()")
    assert ask('MKCOL', '/Names')[0] == 201
    for number, name in enumerate(NAMES):
        for encode in (quote, loose):
            content = f'{number} {name}'.encode()
            path, moved = f'/Names/{name}', f'/Names/moved {name}'
            assert ask('PUT', path, content, encode=encode)[0] == 201, name
            assert path in listed('/Names'), (path, listed('/Names'))
            assert ask('MOVE', path, headers={'Destination': base_url + encode(moved)}, encode=encode)[0] == 201, name
            assert moved in listed('/Names') and path not in listed('/Names'), (moved, listed('/Names'))
            assert ask('GET', moved, encode=encode) == (200, content), name
            assert ask('DELETE', moved, encode=encode)[0] == 204, name
    assert ask('PUT', '/Missing/a.epub', b'x')[0] == 409
    assert ask('PUT', '/Names', b'x')[0] == 405
    print(f'PASS: {len(NAMES)} names over WebDAV, and the status of an impossible upload')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--env', default='eego-a4-simulator')
    parser.add_argument('--program', help='simulator to run instead of the one built for --env')
    args = parser.parse_args()
    run_simulator(args.program or ROOT / '.pio/build' / args.env / 'program', check)
