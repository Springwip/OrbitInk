"""Détection des ports série USB."""

from __future__ import annotations

import sys
from dataclasses import dataclass

from . import reference


@dataclass
class PortInfo:
    device: str
    description: str
    vid: int | None
    pid: int | None
    serial_number: str | None

    @property
    def is_espressif(self) -> bool:
        return self.vid == reference.ESPRESSIF_USB_VID

    @property
    def is_usb_serial_jtag(self) -> bool:
        return self.is_espressif and self.pid in reference.USB_SERIAL_JTAG_PIDS

    def label(self) -> str:
        ids = f"{self.vid:04X}:{self.pid:04X}" if self.vid is not None and self.pid is not None else "sans identifiant USB"
        kind = " · USB Serial/JTAG Espressif" if self.is_usb_serial_jtag else (" · Espressif" if self.is_espressif else "")
        return f"{self.device} ({self.description or 'inconnu'}, {ids}{kind})"


class PortError(RuntimeError):
    pass


def validate_port(device: str) -> str:
    """Refuse tout port réseau (rfc2217://, socket://…) : l'outil reste local."""
    if "://" in device:
        raise PortError(f"Port réseau refusé : {device}. Seuls les ports série locaux sont acceptés.")
    return device


def list_ports(lister=None) -> list[PortInfo]:
    if lister is None:
        from serial.tools import list_ports as lp

        lister = lp.comports
    out = []
    for p in lister():
        dev = p.device
        # Sur macOS, /dev/cu.* convient à un logiciel qui initie la connexion ;
        # /dev/tty.* attend la ligne DCD et peut bloquer.
        if sys.platform == "darwin" and dev.startswith("/dev/tty."):
            continue
        if dev.startswith("/dev/cu.Bluetooth") or "debug-console" in dev:
            continue
        out.append(PortInfo(dev, p.description or "", p.vid, p.pid, p.serial_number))
    out.sort(key=lambda x: (not x.is_usb_serial_jtag, not x.is_espressif, x.device))
    return out


def pick_candidate(ports: list[PortInfo]) -> PortInfo | None:
    """Choix automatique : un seul port Espressif, sinon aucun (l'utilisateur choisit)."""
    esp = [p for p in ports if p.is_espressif]
    if len(esp) == 1:
        return esp[0]
    return None
