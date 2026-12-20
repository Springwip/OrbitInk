#!/usr/bin/env python3
"""Report how a change moves the complexity of the C/C++ files it touches.

Informative only: the firmware already holds hundreds of functions above the
thresholds, so a global gate would either block everything or be ignored. The
report compares each touched function with its state on the base revision and
sorts it into one of these groups:

  new      a function that did not exist on the base and is above a threshold
  worse    a function that exists on both sides, is above a threshold, and got worse
  moved    a function whose body is unchanged but now lives in another file
           (an extraction that moves historic code is not new complexity)
  better   a function above a threshold on the base that got better
  files    a file above the line threshold that grew

Usage:
  python3 scripts/complexity_report.py --base origin/develop [--head HEAD]
                                       [--summary "$GITHUB_STEP_SUMMARY"] [--fail-on-new]

Needs the `lizard` Python package (pinned in the CI job). Exits 0 unless
--fail-on-new is given and the "new" or "worse" groups are not empty.
"""

from __future__ import annotations

import argparse
import dataclasses
import hashlib
import re
import subprocess
import sys

try:
    import lizard
except ImportError:  # pragma: no cover - reported to the user
    sys.stderr.write("complexity_report: the 'lizard' package is required (pip install lizard==1.26.2)\n")
    sys.exit(2)

SOURCE_SUFFIXES = (".c", ".cc", ".cpp", ".h", ".hpp")
SOURCE_ROOTS = ("src/", "lib/", "include/")
# Generated outputs: never edited by hand, so their complexity is not a review signal.
GENERATED = (
    re.compile(r"\.generated\.h$"),
    re.compile(r"^lib/I18n/I18n(Keys|Strings)\.(h|cpp)$"),
    re.compile(r"/hyphenation/generated/"),
    re.compile(r"^src/components/icons/.*\.h$"),
    re.compile(r"^lib/EpdFont/builtinFonts/"),
    re.compile(r"^src/simulator/"),
)


@dataclasses.dataclass(frozen=True)
class Thresholds:
    ccn: int = 15
    length: int = 100
    nesting: int = 4
    params: int = 6
    file_lines: int = 1500


@dataclasses.dataclass
class Function:
    path: str
    name: str
    signature: str
    line: int
    ccn: int
    length: int
    nesting: int
    params: int
    body_hash: str

    def over(self, t: Thresholds) -> list[str]:
        out = []
        if self.ccn > t.ccn:
            out.append(f"CCN {self.ccn}")
        if self.length > t.length:
            out.append(f"{self.length} lines")
        if self.nesting > t.nesting:
            out.append(f"nesting {self.nesting}")
        if self.params > t.params:
            out.append(f"{self.params} params")
        return out

    def metrics(self) -> tuple[int, int, int, int]:
        return (self.ccn, self.length, self.nesting, self.params)


def is_tracked_source(path: str) -> bool:
    return (
        path.endswith(SOURCE_SUFFIXES)
        and path.startswith(SOURCE_ROOTS)
        and not any(p.search(path) for p in GENERATED)
    )


def short_name(name: str) -> str:
    return name.rsplit("::", 1)[-1]


def git(repo: str, *args: str) -> str:
    return subprocess.run(["git", "-C", repo, *args], check=True, capture_output=True, text=True).stdout


def file_at(repo: str, rev: str | None, path: str) -> str | None:
    if rev is None:
        try:
            with open(f"{repo}/{path}", encoding="utf-8", errors="replace") as handle:
                return handle.read()
        except FileNotFoundError:
            return None
    proc = subprocess.run(["git", "-C", repo, "show", f"{rev}:{path}"], capture_output=True)
    if proc.returncode != 0:
        return None
    return proc.stdout.decode("utf-8", errors="replace")


def changed_files(repo: str, base: str, head: str | None) -> list[str]:
    args = ["diff", "--name-only", "--no-renames", base]
    if head is not None:
        args.append(head)
    return sorted(p for p in git(repo, *args).splitlines() if is_tracked_source(p))


_WS = re.compile(r"\s+")


def count_params(long_name: str) -> int:
    """Parameters in a signature, counted here: lizard's own count drops to 0 in
    some files (after a member-pointer template argument), which would make every
    later function look worse in the head revision."""
    start = long_name.find("(")
    if start < 0:
        return 0
    depth, count, current = 0, 0, ""
    for ch in long_name[start + 1 :]:
        if ch in "(<[{":
            depth += 1
        elif ch in ")>]}":
            if depth == 0:
                break
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
            current = ""
            continue
        current += ch
    params = count + (1 if current.strip() else 0)
    return 0 if params == 1 and current.strip() == "void" and count == 0 else params


def analyze(path: str, code: str) -> list[Function]:
    analyzer = lizard.FileAnalyzer(lizard.get_extensions(["NS"]))
    result = analyzer.analyze_source_code(path, code)
    lines = code.splitlines()
    out = []
    for f in result.function_list:
        body = "\n".join(lines[f.start_line - 1 : f.end_line])
        # The name line is part of the body, so a renamed function is not "moved".
        digest = hashlib.sha1(_WS.sub("", body).encode()).hexdigest()
        out.append(
            Function(
                path=path,
                name=f.name,
                signature="".join(f.long_name.split()),  # lizard spaces tokens differently from run to run
                line=f.start_line,
                ccn=f.cyclomatic_complexity,
                length=f.length,
                nesting=getattr(f, "max_nested_structures", 0),
                params=count_params(f.long_name),
                body_hash=digest,
            )
        )
    return out


@dataclasses.dataclass
class Report:
    new: list[Function] = dataclasses.field(default_factory=list)
    worse: list[tuple[Function, Function]] = dataclasses.field(default_factory=list)
    moved: list[tuple[Function, Function]] = dataclasses.field(default_factory=list)
    adapted: list[tuple[Function, Function]] = dataclasses.field(default_factory=list)
    better: list[tuple[Function, Function]] = dataclasses.field(default_factory=list)
    files: list[tuple[str, int, int]] = dataclasses.field(default_factory=list)
    touched: int = 0


def build_report(repo: str, base: str, head: str | None, t: Thresholds) -> Report:
    report = Report()
    paths = changed_files(repo, base, head)
    report.touched = len(paths)
    base_funcs: dict[str, list[Function]] = {}
    head_funcs: dict[str, list[Function]] = {}
    for path in paths:
        before = file_at(repo, base, path)
        after = file_at(repo, head, path)
        base_funcs[path] = analyze(path, before) if before is not None else []
        head_funcs[path] = analyze(path, after) if after is not None else []
        if after is not None:
            n_after = len(after.splitlines())
            n_before = len(before.splitlines()) if before is not None else 0
            if n_after > t.file_lines and n_after > n_before:
                report.files.append((path, n_before, n_after))

    by_hash: dict[str, Function] = {}
    for funcs in base_funcs.values():
        for f in funcs:
            by_hash.setdefault(f.body_hash, f)

    # Functions that left their file: a function of the same short name that appears
    # elsewhere with no CCN, length or nesting worse is a move whose body was adapted
    # mechanically (namespace, template parameters, an injected dependency).
    removed_by_name: dict[str, Function] = {}
    for path, funcs in base_funcs.items():
        kept = {f.signature for f in head_funcs.get(path, [])}
        for f in funcs:
            if f.signature not in kept:
                removed_by_name.setdefault(short_name(f.name), f)

    for path, funcs in head_funcs.items():
        same_file = {}
        for f in base_funcs.get(path, []):
            same_file.setdefault(f.signature, f)
        for f in funcs:
            old = same_file.get(f.signature)
            if old is None:
                moved_from = by_hash.get(f.body_hash)
                if moved_from is not None and moved_from.path != path:
                    if f.over(t):
                        report.moved.append((moved_from, f))
                    continue
                adapted_from = removed_by_name.get(short_name(f.name))
                if (
                    adapted_from is not None
                    and adapted_from.path != path
                    # An injected dependency may add a parameter; the logic itself must not grow.
                    and all(a <= b for a, b in zip(f.metrics()[:3], adapted_from.metrics()[:3]))
                ):
                    if f.over(t):
                        report.adapted.append((adapted_from, f))
                    continue
                if f.over(t):
                    report.new.append(f)
                continue
            if f.over(t) and any(a > b for a, b in zip(f.metrics(), old.metrics())):
                report.worse.append((old, f))
            elif old.over(t) and any(a < b for a, b in zip(f.metrics(), old.metrics())):
                report.better.append((old, f))
    return report


def _metrics(f: Function) -> str:
    return f"CCN {f.ccn}, {f.length} lines, nesting {f.nesting}, {f.params} params"


def render(report: Report, base: str, t: Thresholds) -> str:
    out = [
        "## Complexity of the touched C/C++ files (informative)",
        "",
        f"Base `{base}`, {report.touched} file(s). Thresholds: CCN > {t.ccn}, length > {t.length} lines, "
        f"nesting > {t.nesting}, parameters > {t.params}, file > {t.file_lines} lines.",
        "",
    ]

    def section(title: str, rows: list[str]) -> None:
        out.append(f"### {title} ({len(rows)})")
        out.append("")
        out.extend(rows or ["- none"])
        out.append("")

    section(
        "New functions above a threshold",
        [f"- `{f.path}:{f.line}` `{f.name}`: {', '.join(f.over(t))}" for f in report.new],
    )
    section(
        "Functions that got worse",
        [f"- `{n.path}:{n.line}` `{n.name}`: {_metrics(o)} -> {_metrics(n)}" for o, n in report.worse],
    )
    section(
        "Moved without change (historic complexity, not new)",
        [f"- `{n.name}`: `{o.path}:{o.line}` -> `{n.path}:{n.line}` ({', '.join(n.over(t))})" for o, n in report.moved],
    )
    section(
        "Moved with a mechanical adaptation, CCN, length and nesting not worse (historic complexity, not new)",
        [
            f"- `{n.name}`: `{o.path}:{o.line}` -> `{n.path}:{n.line}` ({', '.join(n.over(t))})"
            + (f", params {o.params} -> {n.params}" if n.params != o.params else "")
            for o, n in report.adapted
        ],
    )
    section(
        "Functions that got better",
        [f"- `{n.path}:{n.line}` `{n.name}`: {_metrics(o)} -> {_metrics(n)}" for o, n in report.better],
    )
    section(
        "Large files that grew",
        [f"- `{p}`: {a} -> {b} lines" for p, a, b in report.files],
    )
    return "\n".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--repo", default=".")
    parser.add_argument("--base", required=True, help="base revision, e.g. origin/develop or a merge base")
    parser.add_argument("--head", default=None, help="head revision (default: the working tree)")
    parser.add_argument("--summary", default=None, help="file to append the Markdown report to")
    parser.add_argument("--fail-on-new", action="store_true")
    args = parser.parse_args(argv)

    t = Thresholds()
    report = build_report(args.repo, args.base, args.head, t)
    text = render(report, args.base, t)
    print(text)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(text + "\n")
    if args.fail_on_new and (report.new or report.worse):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
