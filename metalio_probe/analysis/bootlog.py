"""Interprétation hors ligne du journal série capturé au démarrage."""

from __future__ import annotations

import re

from .. import reference
from ..facts import Collection

ANSI = re.compile(r"\x1b\[[0-9;]*m")


def clean(text: str) -> str:
    return ANSI.sub("", text).replace("\r\n", "\n")


def analyse_bootlog(text: str, col: Collection) -> dict:
    text = clean(text)
    found = {}
    for cat, key, label, pattern in reference.BOOTLOG_PATTERNS:
        m = re.search(pattern, text)
        if m:
            found[key] = m.group(1).strip()
            col.add(cat, key, label, found[key], "extrait", "lu dans le journal série du firmware constructeur")
    errors = [ln for ln in text.splitlines() if re.match(r"^E \(\d+\)", ln) or "Guru Meditation" in ln or "abort()" in ln]
    found["error_lines"] = errors[:50]
    if errors:
        col.add("journaux", "log.errors", "Lignes d'erreur au démarrage", len(errors), "extrait")
    found["line_count"] = len(text.splitlines())
    return found
