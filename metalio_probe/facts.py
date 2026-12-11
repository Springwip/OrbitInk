"""Modèle des informations collectées, avec leur provenance.

Chaque information porte une source explicite, pour ne jamais confondre ce qui a
été lu sur l'appareil, ce qui en est déduit et ce que dit seulement la
documentation du fabricant.
"""

from __future__ import annotations

from dataclasses import asdict, dataclass, field
from enum import Enum
from typing import Any


class Source(str, Enum):
    EXTRAIT = "extrait"  # lu sur l'appareil (registres, eFuses, flash, port série)
    DEDUIT = "déduit"  # calculé ou interprété à partir de données extraites
    DOCUMENTATION = "documentation"  # uniquement documentation / sources du fabricant
    OBSERVATION = "observation manuelle"  # saisi par l'utilisateur (écran, étiquette)

    @property
    def label(self) -> str:
        return {
            "extrait": "Extrait de l'appareil",
            "déduit": "Déduit des données extraites",
            "documentation": "Documentation du fabricant uniquement",
            "observation manuelle": "Observation manuelle",
        }[self.value]


CATEGORIES = {
    "puce": "Puce ESP32-S31",
    "carte": "Carte et révision matérielle",
    "flash": "Mémoire flash",
    "psram": "PSRAM",
    "securite": "Sécurité et eFuses",
    "firmware": "Firmware constructeur et bootloader",
    "partitions": "Table des partitions",
    "nvs": "Données NVS",
    "ecran": "Écran, dalle et VCOM",
    "bluetooth": "Module Bluetooth",
    "peripheriques": "Tactile, RTC, batterie, accéléromètre et autres",
    "journaux": "Journaux de démarrage",
    "sauvegarde": "Sauvegardes et empreintes",
}


@dataclass
class Fact:
    category: str
    key: str
    label: str
    value: Any
    source: Source
    detail: str = ""
    sensitive: bool = False

    def to_dict(self) -> dict:
        d = asdict(self)
        d["source"] = self.source.value
        return d


@dataclass
class Unavailable:
    category: str
    label: str
    reason: str

    def to_dict(self) -> dict:
        return asdict(self)


@dataclass
class Collection:
    facts: list[Fact] = field(default_factory=list)
    unavailable: list[Unavailable] = field(default_factory=list)
    warnings: list[str] = field(default_factory=list)
    errors: list[str] = field(default_factory=list)
    recommendations: list[str] = field(default_factory=list)
    steps: list[dict] = field(default_factory=list)

    def add(self, category, key, label, value, source, detail="", sensitive=False) -> Fact:
        assert category in CATEGORIES, category
        f = Fact(category, key, label, value, Source(source), detail, sensitive)
        # Une même clé n'est conservée qu'une fois : la dernière valeur gagne.
        self.facts = [x for x in self.facts if x.key != key]
        self.facts.append(f)
        return f

    def missing(self, category, label, reason) -> None:
        assert category in CATEGORIES, category
        self.unavailable.append(Unavailable(category, label, reason))

    def get(self, key, default=None):
        for f in self.facts:
            if f.key == key:
                return f.value
        return default

    def step(self, name: str, status: str, detail: str = "") -> None:
        self.steps.append({"etape": name, "statut": status, "detail": detail})
