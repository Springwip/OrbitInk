#!/usr/bin/env python3
"""Writes cases/packages.txt: small EPUB packages and how a conforming reader opens them.

The expected answer is computed here with lxml (namespaces) and urllib (RFC 3986), never
with OrbitInk. Rules: EPUB 3.3 (OCF container, package, navigation) and OPF 2.0.1 (NCX).

    pip install lxml && python3 make_package_cases.py
"""
from pathlib import Path
import re
from urllib.parse import unquote, urldefrag, urljoin

from lxml import etree

OCF = "{urn:oasis:names:tc:opendocument:xmlns:container}"
OPF = "{http://www.idpf.org/2007/opf}"
DC = "{http://purl.org/dc/elements/1.1/}"
NCX = "{http://www.daisy.org/z3986/2005/ncx/}"
HTML = "{http://www.w3.org/1999/xhtml}"
OPS = "{http://www.idpf.org/2007/ops}"
OCF_TYPE = "application/oebps-package+xml"
NCX_TYPE = "application/x-dtbncx+xml"


# --- the independent reader -------------------------------------------------------------

def one_line(text):
    return re.sub(r"[ \t\r\n]+", " ", text or "").strip()


def label(element):
    """Text of a link, images standing for their alternative text (HTML)."""
    parts = []

    def walk(node):
        if node.tag == HTML + "img":
            parts.append(node.get("alt") or node.get("title") or "")
        else:
            parts.append(node.text or "")
            for child in node:
                walk(child)
                parts.append(child.tail or "")
    walk(element)
    return one_line("".join(parts)) or one_line(element.get("title"))


def resolve(base, href):
    url, fragment = urldefrag(urljoin("http://book/" + base, href))
    return unquote(url[len("http://book/"):]), unquote(fragment)


def read(files):
    # lxml follows XML for iso-8859-1, readers follow WHATWG: hand it the encoding to use.
    parse = lambda path: etree.fromstring(files[path].replace(b'encoding="iso-8859-1"', b'encoding="windows-1252"'))
    package_path = next(r.get("full-path") for r in parse("META-INF/container.xml").iter(OCF + "rootfile")
                        if r.get("media-type") == OCF_TYPE)
    package = parse(package_path)
    items = {i.get("id"): (resolve(package_path, i.get("href"))[0], i.get("media-type"),
                           (i.get("properties") or "").split()) for i in package.iter(OPF + "item")}
    spine = package.find(OPF + "spine")
    texts = lambda name: [one_line("".join(e.itertext())) for e in package.iter(DC + name)]
    lines = [f"package {package_path}", f"title {(texts('title') or [''])[0]}",
             f"author {', '.join(texts('creator'))}",
             f"cover {next((h for h, _, p in items.values() if 'cover-image' in p), '')}"]
    lines += [f"spine {items[r.get('idref')][0]}" for r in spine.iter(OPF + "itemref")]

    toc = []
    nav = next((h for h, _, p in items.values() if "nav" in p), None)
    if nav:
        def walk_list(ol, level):
            for li in ol.findall(HTML + "li"):
                link = li.find(HTML + "a")
                if link is not None:
                    toc.append((level, label(link), *resolve(nav, link.get("href"))))
                for inner in li.findall(HTML + "ol"):
                    walk_list(inner, level + 1)
        for element in parse(nav).iter(HTML + "nav"):
            if "toc" in (element.get(OPS + "type") or "").split():
                for ol in element.findall(HTML + "ol"):
                    walk_list(ol, 1)
                break
    if not toc:
        named = items.get(spine.get("toc"))
        ncx = named[0] if named else next((h for h, t, _ in items.values() if t == NCX_TYPE), None)
        if ncx:
            def walk_points(parent, level):
                for point in parent.findall(NCX + "navPoint"):
                    text = "".join(point.find(f"{NCX}navLabel/{NCX}text").itertext())
                    toc.append((level, one_line(text), *resolve(ncx, point.find(NCX + "content").get("src"))))
                    walk_points(point, level + 1)
            walk_points(parse(ncx).find(NCX + "navMap"), 1)
    return lines + [f"toc {level} | {text} | {href} | {anchor}" for level, text, href, anchor in toc]


# --- the books ----------------------------------------------------------------------------

def container(*paths):
    roots = "".join(f'<rootfile full-path="{p}" media-type="{OCF_TYPE}"/>' for p in paths)
    return ('<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
            f"<rootfiles>{roots}</rootfiles></container>")


def package(items="", spine="", chapters=("c1.xhtml", "c2.xhtml"), title="Élégie", author="José Œuf"):
    manifest = items + "".join(f'<item id="c{n}" href="{h}" media-type="application/xhtml+xml"/>'
                               for n, h in enumerate(chapters))
    refs = "".join(f'<itemref idref="c{n}"/>' for n in range(len(chapters)))
    return ('<package xmlns="http://www.idpf.org/2007/opf" version="3.0">'
            f'<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>{title}</dc:title>'
            f"<dc:creator>{author}</dc:creator></metadata><manifest>{manifest}</manifest>"
            f"<spine{spine}>{refs}</spine></package>")


def item(name, href, kind, properties=""):
    extra = f' properties="{properties}"' if properties else ""
    return f'<item id="{name}" href="{href}" media-type="{kind}"{extra}/>'


def nav_page(body):
    return ('<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">'
            f"<head><title>x</title></head><body>{body}</body></html>")


def prefixed(document, prefix):
    """The same document with every element in an explicit namespace prefix."""
    document = re.sub(r"<(/?)([a-zA-Z]+)([\s/>])", rf"<\1{prefix}:\2\3", document)
    return document.replace(" xmlns=", f" xmlns:{prefix}=", 1)


NAV = item("nav", "nav.xhtml", "application/xhtml+xml", "nav")
NCX_ITEM = item("ncx", "toc.ncx", NCX_TYPE)
TOC = ('<nav epub:type="toc"><h1>Table</h1><ol><li><a href="c1.xhtml">Un <em>été</em></a>'
       '<ol><li><a href="c2.xhtml#x">Deux</a></li></ol></li></ol></nav>')
POINTS = ('<navPoint id="a"><navLabel><text>Un été</text></navLabel><content src="{0}c1.xhtml#p%201"/>'
          '<navPoint id="b"><navLabel><text>Deux\n    lignes</text></navLabel><content src="{0}c2.xhtml"/>'
          "</navPoint></navPoint>")


def ncx_page(base=""):
    return ('<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1"><navMap>'
            f"{POINTS.format(base)}</navMap></ncx>")


def book(opf, opf_path="OEBPS/content.opf", box=None, **files):
    named = {"META-INF/container.xml": box or container(opf_path), opf_path: opf}
    return named | {"OEBPS/" + k.replace("__", "/").replace("_", "."): v for k, v in files.items()}


WITH_NAV = package(NAV)
WITH_NCX = package(NCX_ITEM, ' toc="ncx"')
BOOKS = {
    "nav": book(WITH_NAV, nav_xhtml=nav_page(TOC)),
    "ncx": book(WITH_NCX, toc_ncx=ncx_page()),
    "first of several rootfiles": book(WITH_NAV, box=container("OEBPS/content.opf", "OEBPS/other.opf"),
                                       nav_xhtml=nav_page(TOC), other_opf=package(title="Other rendition")),
    "prefixed container": book(WITH_NAV, box=prefixed(container("OEBPS/content.opf"), "c"), nav_xhtml=nav_page(TOC)),
    "prefixed package": book(WITH_NAV.replace("<", "<opf:").replace("<opf:/", "</opf:").replace("opf:dc:", "dc:")
                             .replace("xmlns=", "xmlns:opf="), nav_xhtml=nav_page(TOC)),
    "prefixed ncx": book(WITH_NCX, toc_ncx=prefixed(ncx_page(), "ncx")),
    "prefixed nav": book(WITH_NAV, nav_xhtml=prefixed(nav_page(TOC), "h")),
    "another prefix for epub:type": book(WITH_NAV, nav_xhtml=nav_page(TOC).replace("epub:type", "e:type")
                                         .replace("xmlns:epub", "xmlns:e")),
    "ncx in its own folder": book(package(item("ncx", "toc/toc.ncx", NCX_TYPE), ' toc="ncx"'),
                                  toc__toc_ncx=ncx_page("../")),
    "package at the root, ncx below": book(
        package(item("ncx", "OEBPS/toc.ncx", NCX_TYPE), ' toc="ncx"', ("OEBPS/c1.xhtml", "OEBPS/c2.xhtml")),
        "content.opf", toc_ncx=ncx_page()),
    "spine names one of two ncx": book(package(item("old", "old.ncx", NCX_TYPE) + NCX_ITEM, ' toc="ncx"'),
                                       toc_ncx=ncx_page(), old_ncx=ncx_page().replace("Un été", "Wrong")),
    "ncx with another media type": book(package(item("ncx", "toc.ncx", "text/xml"), ' toc="ncx"'),
                                        toc_ncx=ncx_page()),
    "nav without a toc falls back to ncx": book(package(NAV + NCX_ITEM, ' toc="ncx"'), toc_ncx=ncx_page(),
                                                nav_xhtml=nav_page('<nav><ol><li><a href="c1.xhtml">No type</a></li></ol></nav>')),
    "toc after landmarks and page list": book(WITH_NAV, nav_xhtml=nav_page(
        '<nav epub:type="landmarks"><ol><li><a href="c1.xhtml">Start</a></li></ol></nav><nav epub:type="page-list">'
        '<ol><li><a href="c1.xhtml">1</a></li></ol></nav><section><div>' + TOC + "</div></section>")),
    "label on several source lines": book(WITH_NAV, nav_xhtml=nav_page(TOC.replace("Deux", "\n   Deux\n\t lignes  <b>et</b>\n plus\n"))),
    "label is an image": book(WITH_NAV, nav_xhtml=nav_page(TOC.replace("Deux", '<img src="a.png" alt="Abbaye"/>'))),
    "label is an image with a title": book(WITH_NAV, nav_xhtml=nav_page(TOC.replace("Deux", '<img src="a.png" title="Abbaye"/>'))),
    "label from the link title": book(WITH_NAV, nav_xhtml=nav_page(TOC.replace('#x">Deux', '#x" title="Abbaye"> <i/> '))),
    "dot segments": book(package(NAV, chapters=("./c1.xhtml", "../OEBPS/./c2.xhtml")), nav_xhtml=nav_page(
        TOC.replace("c1.xhtml", "./c1.xhtml").replace("c2.xhtml", "../OEBPS/./c2.xhtml"))),
    "percent escapes": book(package(NAV, chapters=("un%20%C3%A9t%C3%A9.xhtml", "c2.xhtml")), nav_xhtml=nav_page(
        TOC.replace("c1.xhtml", "un%20%C3%A9t%C3%A9.xhtml#%C3%A9"))),
    "cover among other properties": book(package(NAV + item("i", "./im%20a.jpg", "image/jpeg", "svg cover-image")),
                                         nav_xhtml=nav_page(TOC)),
    "comment and CDATA in the title": book(package(NAV, title="A<!-- x --><![CDATA[ & B]]>"), nav_xhtml=nav_page(TOC)),
}
for encoding in ("utf-16", "iso-8859-1", "windows-1252", "iso-8859-15"):
    # The WHATWG Encoding Standard reads what declares iso-8859-1 as windows-1252.
    written = "windows-1252" if encoding == "iso-8859-1" else encoding
    declare = lambda text, e=encoding, w=written: f'<?xml version="1.0" encoding="{e}"?>{text}'.encode(w)
    author = "Œuvre à 5 €" if encoding == "iso-8859-15" else "L’été — “José”"
    BOOKS["encoding " + encoding] = book(declare(package(NAV, author=author)),
                                         nav_xhtml=declare(nav_page(TOC)))


def main():
    out = []
    for name, files in BOOKS.items():
        files = {path: text.encode() if isinstance(text, str) else text for path, text in files.items()}
        out.append(f"=== {name}")
        for path, data in files.items():
            readable = b"encoding=" not in data and "utf-16" not in name
            out += [f"--- file {path}", data.decode()] if readable else [f"--- hex {path}", data.hex()]
        out += ["--- expect", *read(files)]
    target = Path(__file__).parent / "cases/packages.txt"
    target.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"{len(BOOKS)} packages written to {target.name}")


if __name__ == "__main__":
    main()
