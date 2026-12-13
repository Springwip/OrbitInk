"""Expurgation des informations sensibles pour le rapport partageable.

Sont masqués : adresses MAC, identifiants uniques (puce, flash, carte), contenu des
blocs de clés eFuse, toutes les valeurs NVS textuelles ou binaires, les clés NVS
dont le nom évoque un secret, les adresses IP et noms de réseau des journaux.
Restent visibles : modèles, révisions, versions, tailles, adresses de partitions,
empreintes des sauvegardes, états de sécurité, valeur VCOM et référence de dalle.
"""

from __future__ import annotations

import copy
import re

MASK = "[masqué]"

SENSITIVE_KEY = re.compile(
    r"pass|pwd|psk|ssid|token|secret|key|uuid|mac|serial|sn\b|account|user|mail|phone|cookie|session|"
    r"auth|cred|bssid|ip\b|imei|iccid|device_id|uid",
    re.I,
)
NETWORK_NAMESPACES = {"wifi", "network", "nvs.net80211", "app_store", "cloud"}
SAFE_INT_NAMESPACES = {"display", "screen", "frontlight", "ui", "reader_boot", "audio", "clock"}
SENSITIVE_EFUSE = re.compile(r"^(MAC|CUSTOM_MAC|OPTIONAL_UNIQUE_ID|BLOCK_KEY\d|BLOCK_USR_DATA|BLOCK_SYS_DATA\d*|USER_DATA)", re.I)
MAC_RE = re.compile(r"\b([0-9A-Fa-f]{2})[:-]([0-9A-Fa-f]{2})[:-]([0-9A-Fa-f]{2})[:-][0-9A-Fa-f]{2}[:-][0-9A-Fa-f]{2}[:-][0-9A-Fa-f]{2}\b")
IP_RE = re.compile(r"\b(?:\d{1,3}\.){3}\d{1,3}\b")
SSID_RE = re.compile(r"((?:ssid|SSID|bssid|BSSID|password|pwd)\s*[:=]\s*)(\S+)")
SERIAL_RE = re.compile(r"(\bserial(?:_number)?\s*[:=]\s*)(\S+)", re.I)


def mask_mac(text: str) -> str:
    return MAC_RE.sub(lambda m: f"{m.group(1)}:{m.group(2)}:{m.group(3)}:xx:xx:xx", text)


def scrub_text(text: str) -> str:
    text = mask_mac(text)
    text = IP_RE.sub("x.x.x.x", text)
    text = SSID_RE.sub(lambda m: m.group(1) + MASK, text)
    text = SERIAL_RE.sub(lambda m: m.group(1) + MASK, text)
    return text


def redact_nvs_entry(e: dict) -> dict:
    out = {k: e[k] for k in ("namespace", "key", "type", "size", "crc_ok") if k in e}
    sensitive = bool(SENSITIVE_KEY.search(e.get("key", "")))
    is_int = e.get("type", "") in {"u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64"}
    if is_int and not sensitive and e.get("namespace") in SAFE_INT_NAMESPACES and "value" in e:
        out["value"] = e["value"]
    else:
        out["value"] = MASK
    return out


def mask_secret_nvs_entry(e: dict) -> dict:
    """Pour le rapport complet : ne masque que les clés dont le nom évoque un secret."""
    out = dict(e)
    network_text = e.get("namespace") in NETWORK_NAMESPACES and e.get("type") in ("string", "blob")
    if SENSITIVE_KEY.search(e.get("key", "")) or network_text:
        out["value"] = MASK
    return out


def redact_efuses(ef: dict) -> dict:
    out = {"fields": [], "blocks": []}
    for f in ef.get("fields", []):
        g = dict(f)
        if SENSITIVE_EFUSE.match(f.get("name", "")):
            g["value"] = MASK
        out["fields"].append(g)
    for b in ef.get("blocks", []):
        g = {k: v for k, v in b.items() if k != "raw_hex"}
        g["raw_hex"] = b.get("raw_hex") if b.get("id") == 0 else MASK
        out["blocks"].append(g)
    return out


def _walk(obj):
    if isinstance(obj, dict):
        return {k: (MASK if _is_sensitive_field(k, v) else _walk(v)) for k, v in obj.items()}
    if isinstance(obj, list):
        return [_walk(x) for x in obj]
    if isinstance(obj, str):
        return scrub_text(obj)
    return obj


def _is_sensitive_field(key: str, value) -> bool:
    k = key.lower()
    if k in {"mac", "device_mac", "serial_number", "unique_id", "flash_unique_id", "uuid", "port_serial"}:
        return True
    if k in {"raw_hex", "sfdp_raw"}:
        return False
    return False


def redact_report(report: dict) -> dict:
    """Produit une copie expurgée du rapport JSON complet."""
    r = copy.deepcopy(report)
    r["expurge"] = True
    for f in r.get("faits", []):
        if f.get("sensitive"):
            f["value"] = MASK
    if "efuses" in r:
        r["efuses"] = redact_efuses(r["efuses"])
    nvs = r.get("nvs") or {}
    for label, part in nvs.items():
        part["entries"] = [redact_nvs_entry(e) for e in part.get("entries", [])]
    if "journal_demarrage" in r and isinstance(r["journal_demarrage"], dict):
        r["journal_demarrage"].pop("texte", None)
    return _walk(r)
