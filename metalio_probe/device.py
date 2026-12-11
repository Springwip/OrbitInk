"""Accès à l'appareil en mode téléchargement, en lecture seule.

``ReadOnlyDevice`` n'expose que des lectures. Il n'existe dans ce paquet aucune
fonction d'écriture, d'effacement, de gravure d'eFuse ou d'installation, et la
garde de safety.py bloque de toute façon ces trames avant leur envoi.
"""

from __future__ import annotations

import hashlib
import time
from typing import Callable

from . import reference, safety

FLASH_VENDORS = {
    0xC8: "GigaDevice",
    0xEF: "Winbond",
    0x20: "XMC / Micron",
    0x68: "Boya",
    0x0B: "XTX",
    0x5E: "Zbit",
    0x85: "Puya",
    0xC2: "Macronix",
    0x1C: "Eon",
    0x9D: "ISSI",
    0xA1: "Fudan",
    0x46: "XMC (variante)",
}


class DeviceError(RuntimeError):
    """Erreur générique d'accès à l'appareil."""


class ConnectError(DeviceError):
    pass


class ProtectionError(DeviceError):
    """Une protection matérielle empêche l'opération : on s'arrête et on explique."""


class WrongChipError(DeviceError):
    pass


class ExtractionInterrupted(DeviceError):
    pass


def esptool_version() -> tuple[int, ...]:
    import esptool

    return tuple(int(x) for x in esptool.__version__.split(".")[:3] if x.isdigit())


def check_toolchain() -> list[str]:
    """Contrôles préalables côté ordinateur. Renvoie la liste des problèmes."""
    import sys

    problems = []
    if sys.version_info < reference.MIN_PYTHON:
        problems.append(f"Python {'.'.join(map(str, reference.MIN_PYTHON))} ou plus récent est requis.")
    try:
        v = esptool_version()
        if v < reference.MIN_ESPTOOL:
            problems.append(f"esptool {'.'.join(map(str, v))} trop ancien : 5.7.0 au minimum pour l'ESP32-S31.")
    except Exception as e:  # pragma: no cover - dépend de l'environnement
        problems.append(f"esptool introuvable ({e}).")
        return problems
    try:
        from esptool.targets import CHIP_DEFS

        if "esp32s31" not in CHIP_DEFS:
            problems.append("Cette version d'esptool ne connaît pas l'ESP32-S31.")
    except Exception as e:  # pragma: no cover
        problems.append(f"Liste des puces esptool illisible ({e}).")
    try:
        import espefuse.efuse.esp32s31.fields  # noqa: F401
    except Exception as e:
        problems.append(f"espefuse ne prend pas en charge l'ESP32-S31 ({e}).")
    return problems


class ReadOnlyDevice:
    def __init__(self, loader):
        self._esp = loader

    # --- Connexion -----------------------------------------------------------
    @classmethod
    def connect(cls, port: str, connect_mode: str = "default-reset", attempts: int = 3, detector=None) -> "ReadOnlyDevice":
        """Se connecte au chargeur ROM. ``connect_mode`` : default-reset, usb-reset ou no-reset."""
        safety.install_esptool_guard()
        if detector is None:
            from esptool.cmds import detect_chip as detector
        try:
            esp = detector(port=port, baud=115200, connect_mode=connect_mode, connect_attempts=attempts)
        except safety.ReadOnlyViolation:
            raise
        except Exception as e:
            raise ConnectError(_explain_connect_error(e)) from e
        if getattr(esp, "CHIP_NAME", None) != reference.EXPECTED_CHIP:
            name = getattr(esp, "CHIP_NAME", "inconnue")
            try:
                esp._port.close()
            except Exception:
                pass
            raise WrongChipError(f"Puce détectée : {name}. Cet outil est réservé à l'ESP32-S31 de la Metalio 4 Plus.")
        return cls(esp)

    @property
    def loader(self):
        return self._esp

    @property
    def is_stub(self) -> bool:
        return bool(getattr(self._esp, "IS_STUB", False))

    @property
    def secure_download_mode(self) -> bool:
        return bool(getattr(self._esp, "secure_download_mode", False))

    def start_stub(self) -> tuple[bool, str]:
        """Charge le stub officiel en RAM (volatile) pour accélérer la lecture."""
        if self.secure_download_mode:
            return False, "mode téléchargement sécurisé : le stub ne peut pas être chargé"
        if self.is_stub:
            return True, "stub déjà actif"
        try:
            self._esp = self._esp.run_stub()
            return True, "stub chargé en RAM"
        except safety.ReadOnlyViolation:
            raise
        except Exception as e:
            return False, f"stub indisponible ({e}) : lecture par le ROM, beaucoup plus lente"

    def attach_flash(self) -> None:
        # Pas de séquence de réveil XMC ni de reset flash : seulement SPI_ATTACH.
        self._esp.flash_spi_attach(0)

    # --- Lectures ------------------------------------------------------------
    def chip_info(self) -> dict:
        esp = self._esp
        info: dict = {"chip_name": esp.CHIP_NAME}

        def opt(key, fn):
            try:
                info[key] = fn()
            except safety.ReadOnlyViolation:
                raise
            except Exception as e:
                info[key] = None
                info.setdefault("_erreurs", {})[key] = str(e)

        opt("description", esp.get_chip_description)
        opt("features", esp.get_chip_features)
        opt("major_rev", esp.get_major_chip_version)
        opt("minor_rev", esp.get_minor_chip_version)
        opt("pkg_version", esp.get_pkg_version)
        opt("crystal_mhz", esp.get_crystal_freq)
        opt("psram_cap", getattr(esp, "get_psram_cap", lambda: None))
        opt("psram_vendor", getattr(esp, "get_psram_vendor", lambda: None))
        opt("mac", lambda: ":".join(f"{b:02X}" for b in esp.read_mac()))
        opt("usb_serial_jtag", esp.uses_usb_jtag_serial)
        info["secure_download_mode"] = self.secure_download_mode
        info["stub"] = self.is_stub
        return info

    def security_info(self) -> dict | None:
        try:
            si = self._esp.get_security_info()
        except safety.ReadOnlyViolation:
            raise
        except Exception as e:
            return {"erreur": str(e)}
        out = dict(si)
        if "key_purposes" in out:
            out["key_purposes"] = list(out["key_purposes"])
        return out

    def flash_info(self) -> dict:
        esp = self._esp
        if self.secure_download_mode:
            raise ProtectionError("Mode téléchargement sécurisé actif : identification de la flash refusée par le ROM.")
        fid = esp.flash_id()
        vendor = fid & 0xFF
        mem_type = (fid >> 8) & 0xFF
        capacity = (fid >> 16) & 0xFF
        size = None
        try:
            from esptool.cmds import DETECTED_FLASH_SIZES

            label = DETECTED_FLASH_SIZES.get(capacity)
            if label:
                size = int(label.rstrip("MB")) * 1024 * 1024 if label.endswith("MB") else int(label.rstrip("KB")) * 1024
        except Exception:
            label = None
        if size is None and 0x10 <= capacity <= 0x20:
            size = 1 << capacity
        info = {
            "jedec_id": f"0x{fid:06X}",
            "manufacturer_id": f"0x{vendor:02X}",
            "manufacturer": FLASH_VENDORS.get(vendor, "inconnu"),
            "memory_type": f"0x{mem_type:02X}",
            "capacity_code": f"0x{capacity:02X}",
            "size_bytes": size,
        }
        try:
            st = esp.read_status(3)
            info["status_registers"] = f"0x{st:06X}"
            # Bits de protection en écriture (BP0-BP4, SEC/TB, CMP) du registre 1.
            info["block_protect_bits"] = (st >> 2) & 0x1F
        except safety.ReadOnlyViolation:
            raise
        except Exception as e:
            info["status_registers"] = None
            info["status_error"] = str(e)
        try:
            raw = b"".join(esp.read_spiflash_sfdp(a, 32).to_bytes(4, "little") for a in range(0, 64, 4))
            info["sfdp_raw"] = raw.hex()
            info["sfdp_signature_ok"] = raw[:4] == b"SFDP"
            if info["sfdp_signature_ok"]:
                info["sfdp_revision"] = f"{raw[5]}.{raw[4]}"
                info["sfdp_param_headers"] = raw[6] + 1
        except safety.ReadOnlyViolation:
            raise
        except Exception as e:
            info["sfdp_error"] = str(e)
        return info

    def read_flash(self, offset: int, length: int, progress: Callable[[int], None] | None = None,
                   chunk: int = 0x40000) -> bytes:
        if self.secure_download_mode:
            raise ProtectionError(
                "Mode téléchargement sécurisé actif : le ROM refuse toute lecture de la flash. "
                "Aucune extraction n'est possible par USB ; ne cherchez pas à contourner cette protection."
            )
        out = bytearray()
        pos = offset
        end = offset + length
        while pos < end:
            n = min(chunk, end - pos)
            out += self._esp.read_flash(pos, n, None)
            pos += n
            if progress:
                progress(pos - offset)
        return bytes(out)

    def flash_md5(self, offset: int, length: int) -> str:
        """MD5 calculé par la puce elle-même (troisième contrôle indépendant)."""
        return self._esp.flash_md5sum(offset, length).lower()

    def efuses(self) -> dict:
        """Lit les eFuses avec espefuse, sans aucune écriture de registre."""
        from espefuse.efuse.esp32s31.fields import EspEfuses

        if self.secure_download_mode:
            raise ProtectionError("Mode téléchargement sécurisé actif : espefuse ne peut pas lire les eFuses.")
        ef = EspEfuses(self._esp, skip_connect=False)
        _lock_efuse_object(ef)
        fields = []
        for f in ef:
            try:
                value = f.get()
            except Exception as e:  # champ calculé indisponible
                value = f"illisible ({e})"
            if isinstance(value, (bytes, bytearray)):
                value = value.hex()
            fields.append(
                {
                    "name": f.name,
                    "category": f.category,
                    "value": value if isinstance(value, (int, float, bool, str)) or value is None else str(value),
                    "readable": f.is_readable(),
                    "write_protected": not f.is_writeable(),
                    "bit_len": getattr(f, "bit_len", None),
                    "description": getattr(f, "description", ""),
                }
            )
        blocks = []
        for b in ef.blocks:
            try:
                raw = bytes(b.get_raw())
            except Exception:
                raw = b""
            blocks.append({"id": b.id, "name": b.name, "readable": b.is_readable(), "raw_hex": raw.hex()})
        return {"fields": fields, "blocks": blocks}

    def reboot_to_firmware(self) -> None:
        """Redémarrage matériel vers le firmware installé (aucune écriture)."""
        self._esp.hard_reset()

    def close(self) -> None:
        try:
            self._esp._port.close()
        except Exception:
            pass


def _lock_efuse_object(ef) -> None:
    """Défense en profondeur : neutralise toutes les méthodes de gravure de l'objet."""

    def refuse(*a, **k):
        safety.check_efuse_register_write(a[0] if a else 0, a[1] if len(a) > 1 else 0)

    for name in ("write_reg", "update_reg", "efuse_program", "write_efuses", "burn_all", "efuse_controller_setup",
                 "clear_pgm_registers", "set_efuse_timing", "efuse_read"):
        if hasattr(ef, name):
            setattr(ef, name, refuse)


def _explain_connect_error(e: Exception) -> str:
    msg = str(e)
    low = msg.lower()
    if "could not open port" in low or "no such file" in low or "errno 2" in low:
        return f"Port série introuvable ou déjà utilisé ({msg}). Débranchez/rebranchez, fermez tout moniteur série."
    if "permission" in low or "busy" in low or "resource busy" in low:
        return f"Port occupé par un autre programme ({msg}). Fermez Arduino, PlatformIO, l'outil VCOM ou screen."
    if "failed to connect" in low or "no serial data" in low or "timed out" in low:
        return (
            "La puce ne répond pas au chargeur. Passez la liseuse en mode téléchargement "
            "(BOOT maintenu pendant la mise sous tension) puis relancez. "
            f"Détail : {msg}"
        )
    return f"Connexion impossible : {msg}"


def sha256_file(path, block=1 << 20) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(block)
            if not b:
                break
            h.update(b)
    return h.hexdigest()


def now() -> float:
    return time.monotonic()
