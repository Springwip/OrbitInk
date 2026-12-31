#!/usr/bin/env python3
"""Fit a single-colour SVG icon to the pixel grid of one output size.

The icon sources (Lucide, Tabler, OrbitInk) are drawn on a 24-unit grid. Drawn at 20, 25,
26, 28 or 32 px, their 1.7-2 unit strokes fall between pixels, so a 1-bit threshold turns
the same stroke into 1, 2 or 3 px depending on where it lands. This module rewrites an SVG
in output pixels before it is rasterised:

  - the stroke width becomes a whole number of pixels (the scaled width, rounded; 2 px
    when the scaled width is over 1.25 px, as 1 px strokes break on curves);
  - every end point is moved to the nearest pixel edge (even stroke) or pixel centre
    (odd stroke), so straight strokes cover whole pixels; curve control points move
    with their end points, so tangents keep their direction;
  - circles, ellipses and rectangles get centres and radii that put their outer edge
    on a pixel edge; filled shapes get whole-pixel edges;
  - a dot drawn as a zero-length stroke (the "i" of the info icon) becomes a square of
    stroke size on the grid, instead of a blob that a threshold may lose.

Caps, joins and the drawing itself are unchanged. The result is deterministic: the same
SVG and size always give the same output.
"""

import math
import re
import xml.etree.ElementTree as ET

SVG_NS = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG_NS)

_TOKEN = re.compile(r"[MmZzLlHhVvCcSsQqTtAa]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")
_PARAMS = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "Q": 4, "T": 2, "A": 7, "Z": 0}


def _round_half_up(value):
    return math.floor(value + 0.5)


def _round_half_down(value):
    return math.ceil(value - 0.5)


def _tag(element):
    return element.tag.split("}", 1)[-1]


def _number(text, default=0.0):
    if text is None:
        return default
    match = re.match(r"\s*([-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?)", text)
    return float(match.group(1)) if match else default


def _fmt(value):
    text = f"{value:.4f}".rstrip("0").rstrip(".")
    return "0" if text in ("-0", "") else text


def parse_path(d):
    """Return absolute segments: (cmd, args) with cmd in M L C Q A Z and every
    coordinate absolute. H/V become L, S/T become C/Q."""
    tokens = _TOKEN.findall(d)
    segments = []
    index = 0
    cmd = None
    cx = cy = 0.0
    start_x = start_y = 0.0
    last_ctrl = None  # (cmd, x, y) of the previous curve's second control point
    while index < len(tokens):
        token = tokens[index]
        if token.isalpha():
            cmd = token
            index += 1
            if cmd in "Zz":
                segments.append(("Z", ()))
                cx, cy = start_x, start_y
                last_ctrl = None
                continue
        elif cmd is None:
            raise ValueError(f"path data does not start with a command: {d!r}")
        upper = cmd.upper()
        count = _PARAMS[upper]
        values = [float(v) for v in tokens[index:index + count]]
        if len(values) != count:
            raise ValueError(f"incomplete {cmd} segment in path {d!r}")
        index += count
        relative = cmd.islower()

        def absolute(x, y):
            return (x + cx, y + cy) if relative else (x, y)

        if upper == "M":
            x, y = absolute(*values)
            segments.append(("M", (x, y)))
            start_x, start_y = x, y
            cx, cy = x, y
            last_ctrl = None
            cmd = "l" if relative else "L"  # implicit line-to after a move-to
        elif upper == "L":
            x, y = absolute(*values)
            segments.append(("L", (x, y)))
            cx, cy = x, y
            last_ctrl = None
        elif upper == "H":
            x = values[0] + (cx if relative else 0.0)
            segments.append(("L", (x, cy)))
            cx = x
            last_ctrl = None
        elif upper == "V":
            y = values[0] + (cy if relative else 0.0)
            segments.append(("L", (cx, y)))
            cy = y
            last_ctrl = None
        elif upper in ("C", "S"):
            if upper == "C":
                x1, y1 = absolute(values[0], values[1])
                x2, y2 = absolute(values[2], values[3])
                x, y = absolute(values[4], values[5])
            else:
                if last_ctrl and last_ctrl[0] == "C":
                    x1, y1 = 2 * cx - last_ctrl[1], 2 * cy - last_ctrl[2]
                else:
                    x1, y1 = cx, cy
                x2, y2 = absolute(values[0], values[1])
                x, y = absolute(values[2], values[3])
            segments.append(("C", (x1, y1, x2, y2, x, y)))
            last_ctrl = ("C", x2, y2)
            cx, cy = x, y
        elif upper in ("Q", "T"):
            if upper == "Q":
                x1, y1 = absolute(values[0], values[1])
                x, y = absolute(values[2], values[3])
            else:
                if last_ctrl and last_ctrl[0] == "Q":
                    x1, y1 = 2 * cx - last_ctrl[1], 2 * cy - last_ctrl[2]
                else:
                    x1, y1 = cx, cy
                x, y = absolute(values[0], values[1])
            segments.append(("Q", (x1, y1, x, y)))
            last_ctrl = ("Q", x1, y1)
            cx, cy = x, y
        elif upper == "A":
            rx, ry, rotation, large, sweep = values[:5]
            x, y = absolute(values[5], values[6])
            segments.append(("A", (rx, ry, rotation, large, sweep, x, y)))
            cx, cy = x, y
            last_ctrl = None
    return segments


def stroke_pixels(width, scale):
    """Whole-pixel stroke width. A 1 px stroke breaks up on curves and diagonals at a 50%
    cutoff, so a stroke drawn wider than 1.25 px keeps 2 px; only real hairlines stay
    at 1 px."""
    scaled = width * scale
    pixels = max(1, _round_half_up(scaled))
    if pixels == 1 and scaled > 1.25:
        pixels = 2
    return pixels


class _Grid:
    """Snaps distances from the middle of the drawing, so that what is symmetrical in the
    drawing stays so in pixels. With an odd size and an even stroke (or the reverse) the
    middle falls between two grid points: the icon then sits half a pixel off, right and down
    or left and up as `side` says for x and y. With `corner`, each point goes to the grid point
    nearest to its scaled place, counted from the corner, whatever the symmetry."""

    def __init__(self, scale, offset, middle, side, px, corner=False):
        self.scale = scale
        if corner:
            self.middle = offset / scale
            self.origin = (offset, offset)
            return
        self.middle = middle
        self.origin = tuple((_round_half_up if after else _round_half_down)(px / 2 - offset) + offset
                            for after in side)

    def distance(self, value):
        scaled = (value - self.middle) * self.scale
        return math.copysign(_round_half_up(abs(scaled)), scaled)

    def x(self, value):
        return self.origin[0] + self.distance(value)

    def y(self, value):
        return self.origin[1] + self.distance(value)


def _half_circles(segments, grid):
    """Snapped ends of the level half circles, by their drawn ends. The centre and the radius
    are snapped, not the two ends: an odd width would leave the top between two pixels."""
    ends = {}
    start = None
    for cmd, args in segments:
        if cmd == "Z":
            continue
        end = tuple(args[-2:])
        if cmd == "A" and args[0] == args[1] and start[1] == end[1] and abs(abs(end[0] - start[0]) - 2 * args[0]) < 1e-6:
            centre = grid.x((start[0] + end[0]) / 2)
            radius = max(1, _round_half_up(args[0] * grid.scale))
            for x, y in (start, end):
                ends[(x, y)] = (centre + math.copysign(radius, x - (start[0] + end[0]) / 2), grid.y(y))
        start = end
    return ends


def fit_path(d, grid, stroke_px):
    """Rewrite path data in output pixels with end points on the grid. Returns
    (path data, dots) where dots are the grid points of zero-length subpaths."""
    out = []
    dots = []
    subpath = []
    sub_start = None
    moved = False
    cur = (0.0, 0.0)          # snapped current point
    cur_orig = (0.0, 0.0)     # current point in source units

    def close_subpath():
        nonlocal subpath, moved
        if subpath and not moved:
            dots.append(sub_start)
        else:
            out.extend(subpath)
        subpath = []
        moved = False

    segments = parse_path(d)
    fixed = _half_circles(segments, grid)

    def snap_point(point):
        return fixed.get(tuple(point)) or (grid.x(point[0]), grid.y(point[1]))

    for cmd, args in segments:
        if cmd == "M":
            close_subpath()
            point = snap_point(args)
            subpath.append(f"M{_fmt(point[0])} {_fmt(point[1])}")
            sub_start = point
            cur, cur_orig = point, args
            continue
        if cmd == "Z":
            subpath.append("Z")
            cur = sub_start
            continue
        end_orig = args[-2:]
        end = snap_point(end_orig)
        start_delta = (cur[0] - cur_orig[0] * grid.scale, cur[1] - cur_orig[1] * grid.scale)
        end_delta = (end[0] - end_orig[0] * grid.scale, end[1] - end_orig[1] * grid.scale)
        if cmd == "L":
            subpath.append(f"L{_fmt(end[0])} {_fmt(end[1])}")
        elif cmd == "C":
            x1 = args[0] * grid.scale + start_delta[0]
            y1 = args[1] * grid.scale + start_delta[1]
            x2 = args[2] * grid.scale + end_delta[0]
            y2 = args[3] * grid.scale + end_delta[1]
            subpath.append("C" + " ".join(_fmt(v) for v in (x1, y1, x2, y2, end[0], end[1])))
        elif cmd == "Q":
            x1 = args[0] * grid.scale + (start_delta[0] + end_delta[0]) / 2
            y1 = args[1] * grid.scale + (start_delta[1] + end_delta[1]) / 2
            subpath.append("Q" + " ".join(_fmt(v) for v in (x1, y1, end[0], end[1])))
        elif cmd == "A":
            rx, ry, rotation, large, sweep = args[:5]
            rx_px, ry_px = rx * grid.scale, ry * grid.scale
            chord = math.hypot(end_orig[0] - cur_orig[0], end_orig[1] - cur_orig[1])
            if rx == ry and abs(chord - 2 * rx) < 1e-6:
                # A half circle (circles are drawn as two of them): keep it round by
                # taking the radius from the snapped diameter.
                rx_px = ry_px = math.hypot(end[0] - cur[0], end[1] - cur[1]) / 2
            subpath.append("A" + " ".join(_fmt(v) for v in (
                rx_px, ry_px, rotation, large, sweep, end[0], end[1])))
        if end != cur:
            moved = True
        cur, cur_orig = end, end_orig
    close_subpath()
    return " ".join(out), dots


def _style(element, parents):
    """Effective fill/stroke/stroke-width of an element (attributes and inheritance)."""
    style = {"fill": "#000", "stroke": "none", "stroke-width": "1"}
    for node in parents + [element]:
        for key in style:
            if key in node.attrib:
                style[key] = node.attrib[key]
        inline = node.attrib.get("style")
        if inline:
            for decl in inline.split(";"):
                if ":" in decl:
                    key, value = (p.strip() for p in decl.split(":", 1))
                    if key in style:
                        style[key] = value
    return style


def fit_svg(svg_text, px, side=(True, True), margin=0, drawn=None):
    """Return the SVG rewritten for a px x px raster with its geometry on the pixel grid, and
    `margin` more pixels on every side. The drawing is scaled to `drawn` pixels, px by default.
    `data-grid="corner"` on the SVG keeps the fit of a drawing chosen pixel for pixel."""
    root = ET.fromstring(svg_text)
    view_box = [float(v) for v in root.attrib.get("viewBox", "0 0 24 24").replace(",", " ").split()]
    if view_box[0] != 0 or view_box[1] != 0 or view_box[2] != view_box[3]:
        raise ValueError(f"unsupported viewBox {view_box}")
    scale = (drawn or px) / view_box[2]
    corner = root.attrib.pop("data-grid", None) == "corner"

    def visit(node, parents):
        for child in list(node):
            tag = _tag(child)
            if "transform" in child.attrib:
                raise ValueError("SVG transforms are not supported by the pixel-grid fit")
            if tag in ("g", "svg"):
                visit(child, parents + [node])
                continue
            if tag not in ("path", "circle", "ellipse", "rect", "line", "polyline", "polygon"):
                continue
            style = _style(child, parents + [node])
            stroked = style["stroke"] not in ("none", "transparent") and _number(style["stroke-width"]) > 0
            filled = style["fill"] not in ("none", "transparent")
            if not stroked and not filled:
                node.remove(child)
                continue
            stroke_px = stroke_pixels(_number(style["stroke-width"]), scale) if stroked else 0
            offset = 0.5 if stroke_px % 2 else 0.0
            grid = _Grid(scale, offset, view_box[2] / 2, side, px, corner)
            if stroked:
                child.set("stroke-width", str(stroke_px))
                if "style" in child.attrib:
                    child.set("style", re.sub(r"stroke-width\s*:[^;]*;?", "", child.attrib["style"]))
            if tag in ("line", "polyline", "polygon"):
                if tag == "line":
                    coords = [_number(child.get(k)) for k in ("x1", "y1", "x2", "y2")]
                else:
                    coords = [float(v) for v in re.findall(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?",
                                                           child.get("points", ""))]
                points = [f"{coords[i]} {coords[i + 1]}" for i in range(0, len(coords) - 1, 2)]
                d = "M" + " L".join(points) + (" Z" if tag == "polygon" else "")
                for key in ("x1", "y1", "x2", "y2", "points"):
                    child.attrib.pop(key, None)
                child.tag = f"{{{SVG_NS}}}path" if child.tag.startswith("{") else "path"
                child.set("d", d)
                tag = "path"
            if tag == "path":
                d, dots = fit_path(child.get("d", ""), grid, stroke_px)
                child.set("d", d)
                for x, y in (dots if stroked else []):
                    size = max(1, stroke_px)
                    dot = ET.Element(f"{{{SVG_NS}}}rect", {
                        "x": _fmt(x - size / 2), "y": _fmt(y - size / 2),
                        "width": str(size), "height": str(size),
                        "fill": style["stroke"] if stroked else style["fill"], "stroke": "none"})
                    node.insert(list(node).index(child) + 1, dot)
                if not d:
                    node.remove(child)
            elif tag in ("circle", "ellipse"):
                cx_src, cy_src = _number(child.get("cx")), _number(child.get("cy"))
                if tag == "circle":
                    rx_src = ry_src = _number(child.get("r"))
                else:
                    rx_src, ry_src = _number(child.get("rx")), _number(child.get("ry"))
                if stroked:
                    cx, cy = grid.x(cx_src), grid.y(cy_src)
                    half = stroke_px / 2
                    rx = max(0.5, _round_half_up(cx + rx_src * scale + half) - cx - half)
                    ry = max(0.5, _round_half_up(cy + ry_src * scale + half) - cy - half)
                else:
                    dx = max(1, _round_half_up(2 * rx_src * scale))
                    dy = max(1, _round_half_up(2 * ry_src * scale))
                    cx = _round_half_up(cx_src * scale - dx / 2) + dx / 2
                    cy = _round_half_up(cy_src * scale - dy / 2) + dy / 2
                    rx, ry = dx / 2, dy / 2
                child.set("cx", _fmt(cx))
                child.set("cy", _fmt(cy))
                if tag == "circle" and rx == ry:
                    child.set("r", _fmt(rx))
                else:
                    child.attrib.pop("r", None)
                    child.tag = f"{{{SVG_NS}}}ellipse" if child.tag.startswith("{") else "ellipse"
                    child.set("rx", _fmt(rx))
                    child.set("ry", _fmt(ry))
            elif tag == "rect":
                x, y = _number(child.get("x")), _number(child.get("y"))
                w, h = _number(child.get("width")), _number(child.get("height"))
                x0, y0 = grid.x(x), grid.y(y)
                x1, y1 = grid.x(x + w), grid.y(y + h)
                child.set("x", _fmt(x0))
                child.set("y", _fmt(y0))
                child.set("width", _fmt(max(1, x1 - x0)))
                child.set("height", _fmt(max(1, y1 - y0)))
                for key in ("rx", "ry"):
                    if key in child.attrib:
                        child.set(key, _fmt(_number(child.get(key)) * scale))

    visit(root, [])
    for key in ("stroke-width",):
        if key in root.attrib:
            stroke_px = stroke_pixels(_number(root.attrib[key]), scale)
            root.set(key, str(stroke_px))
    root.set("viewBox", f"{-margin} {-margin} {px + 2 * margin} {px + 2 * margin}")
    root.set("width", str(px + 2 * margin))
    root.set("height", str(px + 2 * margin))
    return ET.tostring(root, encoding="unicode")
