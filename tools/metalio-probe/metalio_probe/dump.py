"""Double extraction intégrale de la flash et vérification des empreintes."""

from __future__ import annotations

import hashlib
import os
from dataclasses import dataclass
from pathlib import Path
from typing import Callable

from .device import ExtractionInterrupted, ProtectionError, ReadOnlyDevice


@dataclass
class DumpResult:
    path: Path
    size: int
    sha256: str
    md5: str
    seconds: float

    def to_dict(self) -> dict:
        return {"fichier": self.path.name, "taille": self.size, "sha256": self.sha256, "md5": self.md5,
                "duree_s": round(self.seconds, 1)}


def dump_once(dev: ReadOnlyDevice, size: int, path: Path, progress: Callable[[int, int], None] | None = None,
              chunk: int = 0x40000, clock=None) -> DumpResult:
    """Lit toute la flash dans ``path``. Écrit d'abord ``*.partiel`` puis renomme.

    En cas d'interruption (Ctrl+C, câble débranché, erreur), le fichier partiel est
    renommé ``*.incomplet`` : il ne doit jamais servir à une restauration.
    """
    import time

    clock = clock or time.monotonic
    part = path.with_name(path.name + ".partiel")
    sha = hashlib.sha256()
    md5 = hashlib.md5()
    start = clock()
    done = 0
    try:
        with open(part, "wb") as f:
            while done < size:
                n = min(chunk, size - done)
                data = dev.read_flash(done, n, None, chunk=n)
                if len(data) != n:
                    raise ExtractionInterrupted(f"lecture courte à 0x{done:X} ({len(data)}/{n} octets)")
                f.write(data)
                sha.update(data)
                md5.update(data)
                done += n
                if progress:
                    progress(done, size)
            f.flush()
            os.fsync(f.fileno())
    except ProtectionError:
        _mark_incomplete(part)
        raise
    except KeyboardInterrupt as e:
        bad = _mark_incomplete(part)
        raise ExtractionInterrupted(f"interrompue par l'utilisateur à 0x{done:X} ; fichier partiel : {bad.name}") from e
    except ExtractionInterrupted:
        _mark_incomplete(part)
        raise
    except Exception as e:
        bad = _mark_incomplete(part)
        raise ExtractionInterrupted(f"erreur à 0x{done:X} : {e} ; fichier partiel : {bad.name}") from e
    part.replace(path)
    os.chmod(path, 0o444)  # lecture seule sur le disque aussi
    return DumpResult(path, size, sha.hexdigest(), md5.hexdigest(), clock() - start)


def _mark_incomplete(part: Path) -> Path:
    bad = part.with_name(part.name.replace(".partiel", ".incomplet"))
    if part.exists():
        part.replace(bad)
    return bad


def first_differences(a: Path, b: Path, block: int = 4096, limit: int = 20) -> list[str]:
    diffs = []
    with open(a, "rb") as fa, open(b, "rb") as fb:
        off = 0
        while len(diffs) < limit:
            x = fa.read(block)
            y = fb.read(block)
            if not x and not y:
                break
            if x != y:
                diffs.append(f"0x{off:08X}")
            off += block
    return diffs


@dataclass
class Verification:
    identical: bool
    chip_md5: str | None
    chip_md5_ok: bool | None
    differing_sectors: list[str]

    def to_dict(self) -> dict:
        return {
            "extractions_identiques": self.identical,
            "md5_calcule_par_la_puce": self.chip_md5,
            "md5_puce_concorde": self.chip_md5_ok,
            "secteurs_differents": self.differing_sectors,
        }


def verify(a: DumpResult, b: DumpResult, chip_md5: str | None) -> Verification:
    identical = a.sha256 == b.sha256 and a.size == b.size
    diffs = [] if identical else first_differences(a.path, b.path)
    md5_ok = None if chip_md5 is None else (chip_md5 == a.md5 == b.md5)
    return Verification(identical, chip_md5, md5_ok, diffs)


def write_checksums(out: Path, entries: dict[str, str]) -> Path:
    """Fichier compatible avec ``shasum -a 256 -c`` (chemins relatifs à son dossier)."""
    lines = [f"{h}  {name}" for name, h in sorted(entries.items())]
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return out
