"""Garde de lecture seule.

Toute trame envoyée à la puce par esptool passe par ``ESPLoader.write``. Ce module
remplace cette méthode par une version qui décode chaque trame et la refuse si elle
peut modifier l'appareil de façon durable. C'est le point de passage unique : même
un appel accidentel à ``write_flash``, ``erase_flash`` ou à une gravure d'eFuse
échoue avant qu'un seul octet ne parte sur le câble.

Politique (liste blanche, tout le reste est refusé) :

* commandes de lecture du chargeur ROM et du stub : SYNC, READ_REG, SPI_ATTACH,
  SPI_SET_PARAMS, CHANGE_BAUDRATE, READ_FLASH_SLOW, READ_FLASH, SPI_FLASH_MD5,
  GET_SECURITY_INFO ;
* chargement du stub officiel d'Espressif **en RAM** (MEM_BEGIN/MEM_DATA/MEM_END),
  uniquement vers la SRAM de l'ESP32-S31 : la RAM est volatile, rien ne subsiste
  après une coupure ;
* WRITE_REG uniquement vers trois blocs de registres volatils de l'ESP32-S31 :
  le contrôleur SPI de la flash (pour envoyer des commandes de **lecture** comme
  RDID ou SFDP), le chien de garde basse consommation (qu'esptool désactive
  pendant la session USB) et l'écriture factice de temporisation d'esptool ;
* le contrôleur SPI ne peut déclencher qu'une commande flash de la liste
  ``ALLOWED_SPI_FLASH_COMMANDS`` (aucune commande d'écriture, d'effacement,
  d'activation d'écriture ni de modification des registres d'état) ;
* le bloc eFuse est interdit en écriture, sans exception.

Les constantes de l'ESP32-S31 sont recopiées ici volontairement : une future version
d'esptool ne peut pas élargir la politique. Les tests vérifient qu'elles concordent
avec celles d'esptool 5.7.0.
"""

from __future__ import annotations

import socket
import struct
import threading
from collections import Counter
from dataclasses import dataclass, field

S31_CHIP_NAME = "ESP32-S31"

# Codes de commande du protocole série d'Espressif (esptool/loader.py).
OP_NAMES = {
    0x02: "FLASH_BEGIN",
    0x03: "FLASH_DATA",
    0x04: "FLASH_END",
    0x05: "MEM_BEGIN",
    0x06: "MEM_END",
    0x07: "MEM_DATA",
    0x08: "SYNC",
    0x09: "WRITE_REG",
    0x0A: "READ_REG",
    0x0B: "SPI_SET_PARAMS",
    0x0D: "SPI_ATTACH",
    0x0E: "READ_FLASH_SLOW",
    0x0F: "CHANGE_BAUDRATE",
    0x10: "FLASH_DEFL_BEGIN",
    0x11: "FLASH_DEFL_DATA",
    0x12: "FLASH_DEFL_END",
    0x13: "SPI_FLASH_MD5",
    0x14: "GET_SECURITY_INFO",
    0x19: "SDC_VERIF_BEGIN",
    0x1A: "SDC_VERIF_DATA",
    0x1B: "SDC_VERIF_END",
    0x1C: "SDC_GEN_BEGIN",
    0x1D: "SDC_GEN_DATA",
    0x1E: "SDC_GEN_END",
    0xD0: "ERASE_FLASH",
    0xD1: "ERASE_REGION",
    0xD2: "READ_FLASH",
    0xD3: "RUN_USER_CODE",
    0xD4: "FLASH_ENCRYPT_DATA",
    0xD5: "SPI_NAND_ATTACH",
    0xD6: "SPI_NAND_READ_SPARE",
    0xD7: "SPI_NAND_WRITE_SPARE",
    0xD8: "SPI_NAND_READ_FLASH",
    0xD9: "SPI_NAND_WRITE_FLASH_BEGIN",
    0xDA: "SPI_NAND_WRITE_FLASH_DATA",
    0xDB: "SPI_NAND_ERASE_FLASH",
    0xDC: "SPI_NAND_ERASE_REGION",
    0xDD: "SPI_NAND_READ_PAGE_DEBUG",
    0xDE: "SPI_NAND_WRITE_FLASH_END",
}

# Commandes sans effet durable, autorisées telles quelles.
READ_ONLY_OPS = {
    0x08,  # SYNC
    0x0A,  # READ_REG
    0x0B,  # SPI_SET_PARAMS : paramètres de taille en RAM du chargeur
    0x0D,  # SPI_ATTACH
    0x0E,  # READ_FLASH_SLOW
    0x0F,  # CHANGE_BAUDRATE
    0x13,  # SPI_FLASH_MD5 : la puce calcule un MD5 d'une zone, en lecture
    0x14,  # GET_SECURITY_INFO
    0xD2,  # READ_FLASH (stub)
}
# Commandes autorisées sous condition (vérifiées une par une).
CONDITIONAL_OPS = {0x05, 0x06, 0x07, 0x09}

# --- Constantes ESP32-S31 (esptool 5.7.0, targets/esp32s31.py) -----------------
S31_SRAM = (0x2F000000, 0x2F080000)
S31_EFUSE_BLOCK = (0x20715000, 0x20716000)
S31_SPI_REG_BASE = 0x20501000
S31_SPI_CMD_REG = S31_SPI_REG_BASE + 0x00
S31_SPI_USR2_REG = S31_SPI_REG_BASE + 0x20
SPI_CMD_USR = 1 << 18
# Registres SPI qu'esptool écrit pour préparer une commande « utilisateur ».
S31_SPI_WRITABLE = {S31_SPI_REG_BASE + off for off in (0x00, 0x04, 0x18, 0x1C, 0x20, 0x24, 0x28)} | {
    S31_SPI_REG_BASE + 0x58 + 4 * i for i in range(16)
}
S31_LP_WDT_BASE = 0x20801000
S31_LP_WDT_WRITABLE = {S31_LP_WDT_BASE + off for off in (0x00, 0x04, 0x18, 0x1C, 0x20)}
S31_UART_DATE_REG = 0x2038A000 + 0x8C

# Commandes SPI NOR de lecture pure. Rien d'autre ne peut être déclenché.
ALLOWED_SPI_FLASH_COMMANDS = {
    0x9F: "RDID (identifiant JEDEC)",
    0x05: "RDSR (registre d'état 1)",
    0x35: "RDSR2 (registre d'état 2)",
    0x15: "RDSR3 (registre d'état 3)",
    0x5A: "RDSFDP (table SFDP)",
    0x4B: "RDUID (identifiant unique)",
}


class ReadOnlyViolation(RuntimeError):
    """Une opération pouvant modifier l'appareil a été demandée et bloquée."""


@dataclass
class GuardState:
    allowed: Counter = field(default_factory=Counter)
    refused: list = field(default_factory=list)
    mem_upload_active: bool = False
    read_ack_total: int | None = None
    last_spi_usr2_command: int | None = None
    lock: threading.Lock = field(default_factory=threading.Lock)

    def summary(self) -> dict:
        return {
            "operations_autorisees": dict(sorted(self.allowed.items())),
            "operations_refusees": list(self.refused),
        }


STATE = GuardState()


def reset_state() -> None:
    """Remet le journal de la garde à zéro (début de session ou tests)."""
    global STATE
    STATE = GuardState()


def _refuse(reason: str) -> None:
    STATE.refused.append(reason)
    raise ReadOnlyViolation(
        "Opération bloquée par la garde de lecture seule : "
        + reason
        + ". Rien n'a été envoyé à l'appareil."
    )


def _in(addr: int, rng: tuple[int, int], size: int = 4) -> bool:
    return rng[0] <= addr and addr + size <= rng[1]


def _check_write_reg_record(addr: int, value: int, mask: int) -> None:
    if _in(addr, S31_EFUSE_BLOCK):
        _refuse(f"écriture dans le contrôleur eFuse (0x{addr:08X})")
    if addr == S31_UART_DATE_REG:
        if value != 0 or mask != 0:
            _refuse("écriture réelle dans le registre UART_DATE")
        return
    if addr in S31_LP_WDT_WRITABLE:
        return
    if addr in S31_SPI_WRITABLE:
        if addr == S31_SPI_USR2_REG:
            STATE.last_spi_usr2_command = value & 0xFF
        elif addr == S31_SPI_CMD_REG and (value & SPI_CMD_USR):
            cmd = STATE.last_spi_usr2_command
            if cmd is None or cmd not in ALLOWED_SPI_FLASH_COMMANDS:
                shown = "inconnue" if cmd is None else f"0x{cmd:02X}"
                _refuse(f"commande SPI flash {shown} non autorisée (seules les lectures le sont)")
        elif addr == S31_SPI_CMD_REG and value != 0:
            _refuse(f"déclenchement SPI non prévu (valeur 0x{value:08X})")
        return
    _refuse(f"écriture de registre hors liste blanche (0x{addr:08X})")


def check_packet(chip_name: str | None, packet: bytes) -> str:
    """Vérifie une trame avant envoi. Renvoie son nom, ou lève ReadOnlyViolation."""
    with STATE.lock:
        # Accusés de réception du flux READ_FLASH : 4 octets, uniquement pendant
        # une lecture en cours, et jamais au-delà de la longueur demandée.
        if len(packet) == 4 and STATE.read_ack_total is not None:
            (acked,) = struct.unpack("<I", packet)
            if acked > STATE.read_ack_total:
                _refuse("accusé de lecture incohérent")
            if acked == STATE.read_ack_total:
                STATE.read_ack_total = None
            STATE.allowed["READ_FLASH_ACK"] += 1
            return "READ_FLASH_ACK"

        if len(packet) < 8 or packet[0] != 0x00:
            _refuse(f"trame brute non reconnue ({len(packet)} octets)")
        _, op, data_len, _chk = struct.unpack("<BBHI", packet[:8])
        data = packet[8:]
        if data_len != len(data):
            _refuse("longueur de trame incohérente")
        name = OP_NAMES.get(op, f"0x{op:02X}")

        if op in READ_ONLY_OPS:
            if op == 0xD2:
                if len(data) < 16:
                    _refuse("READ_FLASH mal formé")
                _offset, length, _sect, _pk = struct.unpack("<IIII", data[:16])
                STATE.read_ack_total = length
            STATE.allowed[name] += 1
            return name

        if op not in CONDITIONAL_OPS:
            _refuse(f"commande {name} interdite (écriture, effacement ou exécution)")

        if chip_name != S31_CHIP_NAME:
            _refuse(f"{name} refusée tant que la puce n'est pas identifiée comme ESP32-S31")

        if op == 0x09:  # WRITE_REG : un ou plusieurs enregistrements de 16 octets
            if len(data) == 0 or len(data) % 16:
                _refuse("WRITE_REG mal formé")
            for i in range(0, len(data), 16):
                addr, value, mask, _delay = struct.unpack("<IIII", data[i : i + 16])
                _check_write_reg_record(addr, value, mask)
        elif op == 0x05:  # MEM_BEGIN : taille, blocs, taille de bloc, adresse
            size, _blocks, _bsize, offset = struct.unpack("<IIII", data[:16])
            if not (_in(offset, S31_SRAM, max(size, 1))):
                _refuse(f"chargement hors de la SRAM (0x{offset:08X}, {size} octets)")
            STATE.mem_upload_active = True
        elif op == 0x07:  # MEM_DATA
            if not STATE.mem_upload_active:
                _refuse("MEM_DATA sans MEM_BEGIN autorisé")
        elif op == 0x06:  # MEM_END : drapeau, point d'entrée
            if not STATE.mem_upload_active:
                _refuse("MEM_END sans chargement en cours")
            _flag, entry = struct.unpack("<II", data[:8])
            if entry and not _in(entry, S31_SRAM):
                _refuse(f"point d'entrée hors SRAM (0x{entry:08X})")
            STATE.mem_upload_active = False
        STATE.allowed[name] += 1
        return name


_INSTALLED = False


def install_esptool_guard() -> None:
    """Remplace ESPLoader.write par sa version filtrée (idempotent)."""
    global _INSTALLED
    from esptool.loader import ESPLoader

    if _INSTALLED or getattr(ESPLoader.write, "_metalio_guard", False):
        _INSTALLED = True
        return
    original = ESPLoader.write

    def guarded_write(self, packet):
        check_packet(getattr(self, "CHIP_NAME", None), bytes(packet))
        return original(self, packet)

    guarded_write._metalio_guard = True  # type: ignore[attr-defined]
    guarded_write._metalio_original = original  # type: ignore[attr-defined]
    ESPLoader.write = guarded_write
    _INSTALLED = True


def check_efuse_register_write(addr: int, value: int) -> None:
    """Garde pour l'objet eFuse (lecture) : aucune écriture n'est attendue."""
    _refuse(f"écriture eFuse demandée (0x{addr:08X} = 0x{value:08X})")


# --- Réseau -------------------------------------------------------------------

class NetworkBlocked(RuntimeError):
    pass


_NET_INSTALLED = False


def install_network_guard() -> None:
    """Interdit toute connexion IP sortante depuis ce processus.

    L'outil n'a besoin d'aucun réseau : les ports série sont des fichiers de
    périphérique. Les ports réseau d'esptool (rfc2217://, socket://) sont refusés
    séparément par ports.py.
    """
    global _NET_INSTALLED
    if _NET_INSTALLED:
        return

    def _blocked(*_a, **_k):
        raise NetworkBlocked("metalio-probe n'envoie aucune donnée sur le réseau.")

    socket.create_connection = _blocked  # type: ignore[assignment]
    orig_connect = socket.socket.connect
    orig_connect_ex = socket.socket.connect_ex

    def connect(self, address):
        if self.family in (socket.AF_INET, socket.AF_INET6):
            _blocked()
        return orig_connect(self, address)

    def connect_ex(self, address):
        if self.family in (socket.AF_INET, socket.AF_INET6):
            _blocked()
        return orig_connect_ex(self, address)

    socket.socket.connect = connect  # type: ignore[method-assign]
    socket.socket.connect_ex = connect_ex  # type: ignore[method-assign]
    _NET_INSTALLED = True
