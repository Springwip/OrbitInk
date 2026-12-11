"""Préparation (rédaction seulement) de la procédure de restauration.

Ce module produit un document. Il ne lance aucune commande et n'importe ni
esptool ni subprocess : la restauration reste une décision manuelle.
"""

from __future__ import annotations

from importlib import resources
from pathlib import Path


def render(dump_name: str, dump_size: int, dump_sha256: str, raw_dir: Path, port: str, date: str,
           chip_description: str, secure_boot, flash_encryption) -> str:
    template = resources.files("metalio_probe").joinpath("templates/restauration.md").read_text(encoding="utf-8")

    def yn(v):
        return "oui" if v is True else ("non" if v is False else "inconnu")

    return template.format(
        dump_name=dump_name,
        dump_size=dump_size,
        dump_sha256=dump_sha256,
        raw_dir=str(raw_dir),
        port=port or "/dev/cu.usbmodemXXXX",
        date=date,
        chip_description=chip_description or "ESP32-S31",
        secure_boot=yn(secure_boot),
        flash_encryption=yn(flash_encryption),
    )


def write_procedure(out_dir: Path, **kw) -> Path:
    path = out_dir / "restauration" / "PROCEDURE-RESTAURATION.md"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(render(raw_dir=out_dir / "brut", **kw), encoding="utf-8")
    return path
