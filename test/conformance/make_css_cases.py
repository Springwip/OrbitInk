#!/usr/bin/env python3
"""Writes cases/css.txt: style sheets, elements, and the values CSS gives each element.

The cascade is computed here by cssselect2 and tinycss2, never by OrbitInk. Random sheets
come from a fixed seed; the hand-written ones cover what publishers really write.

    pip install tinycss2 cssselect2 && python3 make_css_cases.py

Left out on purpose, because OrbitInk does not follow CSS there (see the quality notes):
two different selectors of equal specificity on one element (it uses the order of the class
attribute), "!important" beating a stronger selector, and "inherit" cancelling another rule.
"""
from pathlib import Path
import random
import re
import xml.etree.ElementTree as ET

import cssselect2
import tinycss2

SIDES = ("top", "right", "bottom", "left")
LENGTHS = {f"margin-{s}" for s in SIDES} | {"text-indent", "font-size", "width", "height"}
# Unit as OrbitInk stores it, and the factor CSS Values 3 gives (1in = 96px). Viewport units are
# kept as percentages of the page; ex and ch use the 0.5em fallback the specification allows.
UNITS = {"px": ("px", 1), "em": ("em", 1), "rem": ("rem", 1), "pt": ("pt", 1), "%": ("%", 1), "in": ("px", 96),
         "cm": ("px", 96 / 2.54), "mm": ("px", 9.6 / 2.54), "pc": ("px", 16), "vw": ("%", 1), "vh": ("%", 1),
         "ex": ("em", .5), "ch": ("em", .5)}
WORDS = {
    "text-align": dict(left="left", start="left", right="right", end="right", center="center", justify="justify",
                       initial="left"),
    "font-style": dict(normal="normal", italic="italic", oblique="italic", initial="normal"),
    "font-weight": dict(normal="normal", bold="bold", bolder="bold", lighter="normal", initial="normal",
                        **{str(n): "bold" if n >= 700 else "normal" for n in range(100, 1000, 100)}),
    "display": dict(none="none", block="block", inline="inline"),
}


def computed(name, value):
    """The value OrbitInk should report, or None when CSS ignores or inherits the declaration."""
    if name in WORDS:
        return WORDS[name].get(value)
    if value in ("auto", "initial") and name.startswith("margin") or value == "initial" and name == "text-indent":
        return "0px"
    match = re.fullmatch(r"([+-]?(?:\d+\.?\d*|\.\d+))([a-z%]*)", value)
    if not match or (match[2] not in UNITS and not (match[2] == "" and float(match[1]) == 0)):
        return None
    unit, factor = UNITS.get(match[2], ("px", 1))
    return f"{float(match[1]) * factor:.3f}".rstrip("0").rstrip(".") + unit


def longhands(declaration):
    name, value = declaration.lower_name, tinycss2.serialize(declaration.value).strip().lower()
    if name == "margin":
        parts = value.split()
        if not 1 <= len(parts) <= 4 or any(computed("margin-top", p) is None for p in parts):
            return
        parts += parts[:1] if len(parts) == 1 else []
        parts += parts[:1] if len(parts) == 2 else []
        parts += parts[1:2] if len(parts) == 3 else []
        yield from ((f"margin-{s}", computed("margin-top", p)) for s, p in zip(SIDES, parts))
    elif name in LENGTHS or name in WORDS:
        result = computed(name, value)
        if result is not None:
            yield name, result


def cascade(sheet, root):
    matcher = cssselect2.Matcher()
    for order, rule in enumerate(tinycss2.parse_stylesheet(sheet, skip_comments=True, skip_whitespace=True)):
        if rule.type != "qualified-rule":
            continue
        declarations = [d for d in tinycss2.parse_blocks_contents(rule.content) if d.type == "declaration"]
        text = [s.strip() for s in tinycss2.serialize(rule.prelude).split(",")]
        for name, selector in zip(text, cssselect2.compile_selector_list(rule.prelude)):
            matcher.add_selector(selector, (order, name, declarations))
    for element in cssselect2.ElementWrapper.from_xml_root(root).iter_subtree():
        found = {}
        for specificity, _, _, (order, selector, declarations) in matcher.match(element):
            for declaration in declarations:
                for name, value in longhands(declaration):
                    found.setdefault(name, []).append((specificity, order, selector, value))
        values, skipped = {}, []
        for name, entries in found.items():
            best = max(e[0] for e in entries)
            if len({e[2] for e in entries if e[0] == best}) > 1:
                skipped.append(name)
            else:
                values[name] = sorted(entries, key=lambda e: e[:2])[-1][3]  # the last one wins
        yield element, values, skipped


def describe(element):
    get = lambda e, key: e.etree_element.get(key) or ""
    chain = []
    while element is not None:
        chain.insert(0, f"{element.local_name},{get(element, 'class')},{get(element, 'id')}")
        element = element.parent
    return ";".join(chain)


PROPERTIES = {
    "text-align": "left center right justify start middle".split(), "font-style": "italic normal oblique bogus".split(),
    "font-weight": "bold normal 700 400 bolder 1.5em".split(),
    "text-indent": "0 1em -1.5em 5% 1cm 2vw 10mm 1pc .5in 3zz".split(), "margin-left": "0 2em 10% 1in auto 3px 2ex".split(),
    "margin": ["0", "1em 0", "0 5%", "1em 2em 3em", "0 auto", "1em 2em 3em 4em", "1em bogus"],
    "display": "none block inline inherit".split(), "width": "50% 10em auto 30vw".split(),
    "font-size": "1.2em 80% 14px 1rem 9pt".split(),
}
SELECTORS = ["p", "div", "span", ".a", ".b", ".c", "p.a", "div.b", "#i1", "div p", ".a p", "div > p", ".b .c", "*",
             "h1", "blockquote p", ".a:hover", "h1, .b", "div.a > p.c", "#i1 span"]
PAGE = "<html><body>%s</body></html>"
FIXED = [
    ("important", ".a { text-align: center !important; font-style: italic ! important; font-weight: bold!important;"
                  " text-indent: 1em !important; margin: 1em 2em !IMPORTANT; display: none !important }",
     '<p class="a"/>'),
    ("keywords that keep the inherited value", ".a { text-align: inherit; font-weight: inherit; font-style: unset;"
     " text-indent: inherit; margin-left: inherit; display: inherit }", '<p class="a"/>'),
    ("data url before other declarations", ".a { background: url(data:image/png;base64,iVBORw0KGgo=); text-indent: 2em;"
     " text-align: right } .b { text-align: center }", '<p class="a"/><p class="b"/>'),
    ("invalid declarations are ignored", "p { text-align: justify; font-style: italic; text-indent: 1em; margin: 1em }"
     " p { text-align: middle; font-style: bogus; text-indent: 1zz; margin: 1em bogus }", "<p/>"),
    ("comments and at-rules", "@charset \"utf-8\"; /* .a{text-align:left} */ @page { margin: 2cm }"
     " .a /* x */ { text-align: /* y */ right; }", '<p class="a"/>'),
]


def random_case(rng):
    suffix = rng.choice(["", "", " !important"])
    rules = []
    for _ in range(rng.randint(4, 20)):
        names = rng.sample(list(PROPERTIES), rng.randint(1, 3))
        body = "; ".join(f"{n}: {rng.choice(PROPERTIES[n])}{suffix}" for n in names)
        rules.append(f"{rng.choice(SELECTORS)} {{ {body} }}")

    def element(depth):
        tag = rng.choice(["p", "div", "span", "blockquote", "h1"])
        name = rng.choice(["", "", ' class="a"', ' class="b"', ' class="c"', ' class="a b"', ' id="i1"'])
        inner = "".join(element(depth + 1) for _ in range(rng.randint(0, 3) if depth < 3 else 0))
        return f"<{tag}{name}>{inner}</{tag}>"
    return " ".join(rules), element(0) + element(0)


def main():
    rng = random.Random(20270101)
    cases = FIXED + [(f"random {n}", *random_case(rng)) for n in range(60)]
    out, count = [], 0
    for name, sheet, body in cases:
        out += [f"=== {name}", f"sheet {sheet}"]
        seen = set()
        for element, values, skipped in cascade(sheet, ET.fromstring(PAGE % body)):
            where = describe(element)
            if where in seen:
                continue
            seen.add(where)
            count += len(values)
            text = " ".join(f"{k}={v}" for k, v in sorted(values.items()))
            out.append(f"{where} | {text} | {' '.join(sorted(skipped))}")
    target = Path(__file__).parent / "cases/css.txt"
    target.write_text("\n".join(out) + "\n", encoding="utf-8")
    print(f"{len(cases)} sheets, {count} values written to {target.name}")


if __name__ == "__main__":
    main()
