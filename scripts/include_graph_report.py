#!/usr/bin/env python3
"""Report the include graph between firmware modules.

A module is a library (`lib/<name>`), `include`, a `src/` folder (`src/util`,
`src/sync`...), an activity group (`src/activities/<group>`), or the files at
the root of `src/`. The report lists:

  - the includes from a library into `src/` (a library that needs the
    application cannot be built or tested alone, and it merges modules into one
    dependency cycle);
  - the dependency cycles between modules (strongly connected components);
  - include cycles between single files.

`--max-lib-to-src N` turns the first list into a gate: the script fails when a
change adds a library -> `src/` include beyond the N already known.

Usage:
  python3 scripts/include_graph_report.py [--root .] [--summary FILE] [--max-lib-to-src N]
"""

from __future__ import annotations

import argparse
import collections
import os
import re
import subprocess
import sys

SUFFIXES = (".c", ".cc", ".cpp", ".h", ".hpp")
ROOTS = ("src", "lib", "include")
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)


def list_files(root: str) -> list[str]:
    try:
        out = subprocess.run(
            ["git", "-C", root, "ls-files", *ROOTS], check=True, capture_output=True, text=True
        ).stdout.splitlines()
    except (subprocess.CalledProcessError, FileNotFoundError):
        out = []
        for top in ROOTS:
            for d, _, names in os.walk(os.path.join(root, top)):
                out.extend(os.path.relpath(os.path.join(d, n), root) for n in names)
    return sorted(f for f in out if f.endswith(SUFFIXES) and not f.startswith("src/simulator/"))


def module(path: str) -> str:
    parts = path.split("/")
    if parts[0] == "lib":
        return "lib/" + parts[1]
    if parts[0] == "include":
        return "include"
    if len(parts) > 3 and parts[1] == "activities":
        return "src/activities/" + parts[2]
    if len(parts) > 2:
        return "src/" + parts[1]
    return "src/(root)"


def build_edges(root: str, files: list[str]) -> dict[str, set[str]]:
    known = set(files)
    by_suffix: dict[str, list[str]] = collections.defaultdict(list)
    for f in files:
        parts = f.split("/")
        for i in range(len(parts)):
            by_suffix["/".join(parts[i:])].append(f)
    edges: dict[str, set[str]] = collections.defaultdict(set)
    for f in files:
        with open(os.path.join(root, f), encoding="utf-8", errors="replace") as handle:
            text = handle.read()
        for m in INCLUDE.finditer(text):
            target = m.group(1)
            direct = os.path.normpath(os.path.join(os.path.dirname(f), target))
            if direct in known:
                edges[f].add(direct)
                continue
            candidates = by_suffix.get(target)
            if not candidates:
                continue
            # Same folder first, then the shortest path: how the include path order resolves it.
            candidates = sorted(candidates, key=lambda c: (os.path.dirname(c) != os.path.dirname(f), len(c)))
            edges[f].add(candidates[0])
    return edges


def strongly_connected(graph: dict[str, set[str]]) -> list[list[str]]:
    index: dict[str, int] = {}
    low: dict[str, int] = {}
    stack: list[str] = []
    on_stack: set[str] = set()
    out: list[list[str]] = []
    counter = [0]
    nodes = sorted(set(graph) | {b for v in graph.values() for b in v})

    # Iterative Tarjan: the file graph is deep enough to hit Python's recursion limit.
    for start in nodes:
        if start in index:
            continue
        work = [(start, iter(sorted(graph.get(start, ()))))]
        index[start] = low[start] = counter[0]
        counter[0] += 1
        stack.append(start)
        on_stack.add(start)
        while work:
            v, it = work[-1]
            advanced = False
            for w in it:
                if w not in index:
                    index[w] = low[w] = counter[0]
                    counter[0] += 1
                    stack.append(w)
                    on_stack.add(w)
                    work.append((w, iter(sorted(graph.get(w, ())))))
                    advanced = True
                    break
                if w in on_stack:
                    low[v] = min(low[v], index[w])
            if advanced:
                continue
            work.pop()
            if work:
                parent = work[-1][0]
                low[parent] = min(low[parent], low[v])
            if low[v] == index[v]:
                comp = []
                while True:
                    w = stack.pop()
                    on_stack.discard(w)
                    comp.append(w)
                    if w == v:
                        break
                if len(comp) > 1:
                    out.append(sorted(comp))
    return sorted(out, key=lambda c: (-len(c), c))


def analyse(root: str):
    files = list_files(root)
    edges = build_edges(root, files)
    lib_to_src = sorted((a, b) for a, bs in edges.items() for b in bs if a.startswith("lib/") and b.startswith("src/"))
    modules: dict[str, set[str]] = collections.defaultdict(set)
    for a, bs in edges.items():
        for b in bs:
            if module(a) != module(b):
                modules[module(a)].add(module(b))
    return files, lib_to_src, strongly_connected(modules), strongly_connected(edges)


def render(files, lib_to_src, module_cycles, file_cycles) -> str:
    out = ["## Include graph", "", f"{len(files)} source files.", ""]
    out.append(f"### Library -> src/ includes ({len(lib_to_src)})")
    out.append("")
    out.extend([f"- `{a}` -> `{b}`" for a, b in lib_to_src] or ["- none"])
    out.append("")
    out.append(f"### Module cycles ({len(module_cycles)})")
    out.append("")
    out.extend([f"- {len(c)} modules: {', '.join(f'`{m}`' for m in c)}" for c in module_cycles] or ["- none"])
    out.append("")
    out.append(f"### File include cycles ({len(file_cycles)})")
    out.append("")
    out.extend([f"- {', '.join(f'`{m}`' for m in c)}" for c in file_cycles] or ["- none"])
    return "\n".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", default=".")
    parser.add_argument("--summary", default=None)
    parser.add_argument("--max-lib-to-src", type=int, default=None)
    args = parser.parse_args(argv)

    files, lib_to_src, module_cycles, file_cycles = analyse(args.root)
    text = render(files, lib_to_src, module_cycles, file_cycles)
    print(text)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(text + "\n")
    if args.max_lib_to_src is not None and len(lib_to_src) > args.max_lib_to_src:
        sys.stderr.write(
            f"include_graph_report: {len(lib_to_src)} library -> src/ includes, at most "
            f"{args.max_lib_to_src} allowed. A library must not include application code.\n"
        )
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
