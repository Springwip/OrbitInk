#!/usr/bin/env python3
"""Reject commits that are not published under the maintainer's identity.

OrbitInk's commits are published in the maintainer's name only. This check fails when a
commit in the given range:

- has an author or committer that is an AI assistant identity (for example
  "Claude <noreply@anthropic.com>"), whoever wrote the commit;
- is authored by the maintainer and carries an AI co-author trailer or a session link
  ("Co-Authored-By: Claude ...", "Claude-Session: ...", "claude.ai/code").

Commits authored by upstream contributors (CrossPoint, CrossInk, ...) keep their own
trailers untouched: their provenance must be preserved, so only the identity rule
applies to them.

Usage: check_commit_identity.py <revision range>   (e.g. origin/develop..HEAD)
"""

import re
import subprocess
import sys

MAINTAINER_EMAILS = {"24206936+springwip@users.noreply.github.com"}

AI_IDENTITY = re.compile(r"(noreply@anthropic\.com|^claude$|^claude\s*<)", re.IGNORECASE)
AI_TRAILER = re.compile(
    r"^(co-authored-by:\s*claude\b.*|claude-session:.*|.*claude\.ai/code.*|.*generated with \[?claude.*)$",
    re.IGNORECASE | re.MULTILINE,
)

SEP = "\x1f"
END = "\x1e"


def commits(rev_range):
    fmt = SEP.join(["%H", "%an", "%ae", "%cn", "%ce", "%B"]) + END
    out = subprocess.run(
        ["git", "log", "--format=" + fmt, rev_range],
        check=True,
        capture_output=True,
        text=True,
    ).stdout
    for record in out.split(END):
        record = record.lstrip("\n")
        if not record:
            continue
        sha, an, ae, cn, ce, body = record.split(SEP, 5)
        yield sha, an, ae, cn, ce, body


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    problems = []
    count = 0
    for sha, an, ae, cn, ce, body in commits(sys.argv[1]):
        count += 1
        short = sha[:9]
        for role, name, email in (("author", an, ae), ("committer", cn, ce)):
            if AI_IDENTITY.search(email) or AI_IDENTITY.search(name):
                problems.append(f"{short}: {role} is '{name} <{email}>'")
        if ae.lower() in MAINTAINER_EMAILS:
            for line in AI_TRAILER.findall(body):
                problems.append(f"{short}: message line '{line.strip()}'")
    if problems:
        print("Commits must be published as Springwip <24206936+Springwip@users.noreply.github.com>")
        print("with no AI co-author trailer or session link:")
        for p in problems:
            print("  " + p)
        return 1
    print(f"{count} commit(s) checked: identity OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
