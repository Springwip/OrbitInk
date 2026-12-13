"""Génération des rapports Markdown et JSON (complet et expurgé)."""

from __future__ import annotations

import json
from pathlib import Path

from . import __version__, redact
from .facts import CATEGORIES, Collection, Source

DISCLAIMER = (
    "Outil temporaire jamais validé sur une Metalio E-Ink 4 Plus physique avant cette exécution. "
    "Les informations « extraites » proviennent de l'appareil, les « déduites » en sont interprétées, "
    "celles marquées « documentation » ne viennent que des sources du fabricant."
)


def recommendations(col: Collection, detail: dict) -> list[str]:
    r: list[str] = []
    g = col.get
    if g("sec.secure_boot") is True:
        r.append("Secure Boot actif : n'installez pas OrbitInk. Un firmware non signé par la clé du fabricant "
                 "ne démarrera pas. Conservez la sauvegarde et étudiez la situation avant toute écriture.")
    if g("sec.flash_encryption") is True:
        r.append("Chiffrement de la flash actif : la sauvegarde est chiffrée par une clé interne. Elle ne se "
                 "restaure que sur cette même puce ; OrbitInk ne peut pas être installé en clair.")
    if g("efuse.DIS_DOWNLOAD_MODE") is True or g("sec.secure_download") is True or g("efuse.ENABLE_SECURITY_DOWNLOAD") is True:
        r.append("Mode téléchargement restreint : l'installation par câble d'OrbitInk sera impossible ou limitée.")
    boot_off = g("bootloader.offset")
    if boot_off and boot_off != "0x2000":
        r.append(f"Bootloader trouvé à {boot_off} et non à 0x2000 : vérifier l'adresse utilisée par l'image "
                 "factory de la beta avant toute installation.")
    elif boot_off == "0x2000":
        r.append("Bootloader à 0x2000 comme prévu par esptool pour l'ESP32-S31 : l'image factory d'OrbitInk "
                 "écrite à 0x0 doit contenir ces deux secteurs de remplissage ; à vérifier dans le build beta.")
    size = g("flash.size_bytes")
    if size and size != 16 * 1024 * 1024:
        r.append(f"Flash de {size // (1024 * 1024)} Mo et non 16 Mo : adapter la table de partitions de la beta.")
    if g("chip.psram_text") and "No Embedded" in str(g("chip.psram_text")):
        r.append("Pas de PSRAM intégrée selon les eFuses : la taille réelle d'une PSRAM externe se lit dans le journal "
                 "de démarrage (« Found … PSRAM ») ; la reporter dans la configuration S31 de la beta.")
    elif g("chip.psram_text"):
        r.append(f"PSRAM : {g('chip.psram_text')}. Reporter cette valeur dans la configuration S31 de la beta "
                 "(taille, mode octal/hex) et dans les contrôles mémoire.")
    vcom = g("vcom.mv") or g("log.vcom")
    if vcom:
        r.append(f"VCOM propre à cette dalle : {vcom} mV. Le pilote EPDiy de la beta doit l'appliquer au TPS65185 "
                 "au lieu d'une valeur fixe (le fabricant le lit dans la puce Bluetooth, emplacement 470).")
    else:
        r.append("VCOM non lu : relever l'étiquette de la dalle ou l'écran Réglages > Écran (« Black depth ») "
                 "avant d'installer OrbitInk, sinon la calibration du fabricant sera perdue pour la beta.")
    if g("pt.vs_vendor") not in (None, "aucun"):
        r.append("La table des partitions diffère de celle publiée par le fabricant : comparer avant de "
                 "réutiliser les partitions model/resources/font_data.")
    if g("fw.active_slot"):
        r.append(f"Firmware actif : {g('fw.active_slot')}. Noter sa version pour suivre les correctifs du fabricant.")
    if g("hwrev.observed"):
        r.append(f"Révision matérielle observée : {g('hwrev.observed')}. Vérifier les broches XSTL/MODE de la beta "
                 "(profil prévu pour la 1.4).")
    else:
        r.append("Révision matérielle non déterminée : la lire sur la carte (1.2, 1.3 ou 1.4) ; les broches "
                 "XSTL et MODE de l'écran en dépendent.")
    if not col.get("backup.identical", False):
        r.append("Sauvegarde non confirmée par deux extractions identiques : ne rien installer.")
    r.append("Conserver le dossier brut/ en deux endroits hors du dépôt Git avant toute écriture sur l'appareil.")
    return r


def build_json(col: Collection, detail: dict, meta: dict) -> dict:
    return {
        "outil": {"nom": "metalio-probe", "version": __version__, **meta.get("outil", {})},
        "date": meta.get("date"),
        "avertissement": DISCLAIMER,
        "mode": meta.get("mode", "appareil"),
        "etapes": col.steps,
        "faits": [f.to_dict() for f in col.facts],
        "non_accessibles": [u.to_dict() for u in col.unavailable],
        "avertissements": col.warnings,
        "erreurs": col.errors,
        "recommandations": col.recommendations,
        **{k: v for k, v in detail.items() if k not in ("nvs_objects",)},
    }


def _fmt(v) -> str:
    if v is True:
        return "oui"
    if v is False:
        return "non"
    if v is None:
        return "—"
    s = str(v)
    return s.replace("|", "\\|").replace("\n", " ")


def build_markdown(report: dict, title: str) -> str:
    out = [f"# {title}", "", f"> {report['avertissement']}", ""]
    out.append(f"- Date : {report.get('date')}")
    out.append(f"- Outil : metalio-probe {report['outil'].get('version')} · esptool {report['outil'].get('esptool', '?')}")
    out.append(f"- Mode : {report.get('mode')}")
    if report.get("expurge"):
        out.append("- **Rapport expurgé** : identifiants et valeurs NVS masqués, destiné à être partagé.")
    else:
        out.append("- **Rapport complet** : contient des identifiants (MAC…). Ne pas publier.")
    out.append("")
    out.append("Sources : " + " · ".join(f"**{s.value}** = {s.label.lower()}" for s in Source))
    out.append("")

    if report.get("etapes"):
        out += ["## Déroulé", "", "| Étape | Statut | Détail |", "| --- | --- | --- |"]
        for s in report["etapes"]:
            out.append(f"| {_fmt(s['etape'])} | {_fmt(s['statut'])} | {_fmt(s['detail'])} |")
        out.append("")

    facts = report.get("faits", [])
    for cat, cat_label in CATEGORIES.items():
        rows = [f for f in facts if f["category"] == cat]
        missing = [u for u in report.get("non_accessibles", []) if u["category"] == cat]
        if not rows and not missing:
            continue
        out += [f"## {cat_label}", ""]
        if rows:
            out += ["| Information | Valeur | Source | Remarque |", "| --- | --- | --- | --- |"]
            order = {"extrait": 0, "déduit": 1, "observation manuelle": 2, "documentation": 3}
            for f in sorted(rows, key=lambda x: order.get(x["source"], 9)):
                out.append(f"| {_fmt(f['label'])} | {_fmt(f['value'])} | {f['source']} | {_fmt(f['detail'])} |")
            out.append("")
        if missing:
            out.append("Non accessible :")
            for u in missing:
                out.append(f"- {u['label']} : {u['reason']}")
            out.append("")

    bk = report.get("sauvegardes")
    if bk:
        out += ["## Vérification des sauvegardes", ""]
        for d in bk.get("extractions", []):
            out.append(f"- `{d['fichier']}` : {d['taille']} octets, SHA-256 `{d['sha256']}` ({d['duree_s']} s)")
        v = bk.get("verification") or {}
        if v:
            out.append(f"- Extractions identiques : **{_fmt(v.get('extractions_identiques'))}**")
            out.append(f"- MD5 calculé par la puce : `{_fmt(v.get('md5_calcule_par_la_puce'))}` "
                       f"(concorde : {_fmt(v.get('md5_puce_concorde'))})")
            if v.get("secteurs_differents"):
                out.append(f"- Premiers secteurs différents : {', '.join(v['secteurs_differents'])}")
        out.append("")

    pt = report.get("partition_table")
    if pt:
        out += ["## Table des partitions (détail)", "", "| Nom | Type | Sous-type | Adresse | Taille | Indicateurs |",
                "| --- | --- | --- | --- | --- | --- |"]
        for p in pt["partitions"]:
            flags = ", ".join(x for x, on in (("chiffrée", p["encrypted"]), ("lecture seule", p["readonly"])) if on)
            out.append(f"| {p['label']} | {p['type']} | {p['subtype']} | {p['offset_hex']} | {p['size_hex']} | {flags} |")
        out.append("")

    nvs = report.get("nvs") or {}
    for label, part in nvs.items():
        out += [f"## NVS « {label} »", "", "| Espace | Clé | Type | Taille | Valeur |", "| --- | --- | --- | --- | --- |"]
        for e in part.get("entries", [])[:400]:
            out.append(f"| {_fmt(e['namespace'])} | {_fmt(e['key'])} | {e['type']} | {e['size']} | {_fmt(e.get('value'))[:80]} |")
        out.append("")

    if report.get("avertissements"):
        out += ["## Avertissements", ""] + [f"- {w}" for w in report["avertissements"]] + [""]
    if report.get("erreurs"):
        out += ["## Erreurs", ""] + [f"- {w}" for w in report["erreurs"]] + [""]
    out += ["## Recommandations techniques pour OrbitInk", ""] + [f"- {w}" for w in report.get("recommandations", [])] + [""]
    garde = report.get("garde_lecture_seule")
    if garde:
        out += ["## Journal de la garde de lecture seule", "",
                "Opérations envoyées à la puce : " + ", ".join(f"{k} ×{v}" for k, v in garde["operations_autorisees"].items()),
                "", "Opérations refusées : " + (", ".join(garde["operations_refusees"]) or "aucune"), ""]
    return "\n".join(out) + "\n"


def write_reports(out_dir: Path, col: Collection, detail: dict, meta: dict) -> dict[str, Path]:
    full = build_json(col, detail, meta)
    red = redact.redact_report(full)
    paths = {
        "rapport_md": out_dir / "rapports" / "rapport.md",
        "rapport_json": out_dir / "rapports" / "rapport.json",
        "expurge_md": out_dir / "partage" / "rapport-expurge.md",
        "expurge_json": out_dir / "partage" / "rapport-expurge.json",
    }
    for p in paths.values():
        p.parent.mkdir(parents=True, exist_ok=True)
    paths["rapport_json"].write_text(json.dumps(full, ensure_ascii=False, indent=2, default=str), encoding="utf-8")
    paths["rapport_md"].write_text(build_markdown(full, "Diagnostic Metalio E-Ink 4 Plus (complet)"), encoding="utf-8")
    paths["expurge_json"].write_text(json.dumps(red, ensure_ascii=False, indent=2, default=str), encoding="utf-8")
    paths["expurge_md"].write_text(build_markdown(red, "Diagnostic Metalio E-Ink 4 Plus (expurgé)"), encoding="utf-8")
    return paths
