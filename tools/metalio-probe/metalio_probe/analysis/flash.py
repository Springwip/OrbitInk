"""Analyse hors ligne d'une image complète de la flash."""

from __future__ import annotations

from .. import reference
from ..facts import Collection
from . import content, images, nvs, partitions


def analyse_flash(image: bytes, col: Collection, efuse_encryption: bool | None = None) -> dict:
    """Remplit ``col`` et renvoie les données détaillées (dont les valeurs NVS brutes)."""
    detail: dict = {"flash_size": len(image)}

    boot = images.find_bootloader(image)
    if boot is None:
        col.missing("firmware", "Bootloader", "aucune image 0xE9 à 0x2000, 0x0 ou 0x1000")
    else:
        off, info = boot
        detail["bootloader"] = {"offset": f"0x{off:X}", **info}
        col.add("firmware", "bootloader.offset", "Adresse du bootloader", f"0x{off:X}", "extrait",
                "l'ESP32-S31 réserve les deux premiers secteurs : esptool attend 0x2000")
        col.add("firmware", "bootloader.valid", "Bootloader intègre (somme/SHA)", info.get("valid"), "déduit")
        if info.get("bootloader_desc"):
            bd = info["bootloader_desc"]
            col.add("firmware", "bootloader.idf", "ESP-IDF du bootloader", bd["idf_ver"], "extrait")
            col.add("firmware", "bootloader.date", "Date du bootloader", bd["date_time"], "extrait")
        col.add("flash", "bootloader.flash_mode", "Mode flash (en-tête bootloader)", info.get("flash_mode"), "extrait")
        col.add("flash", "bootloader.flash_size", "Taille flash (en-tête bootloader)", info.get("flash_size"), "extrait")
        if not info.get("chip_is_s31", False):
            col.warnings.append(f"Le bootloader déclare la puce n°{info.get('chip_id')}, pas l'ESP32-S31 (32).")

    try:
        table = partitions.find_table(image, reference.DEFAULT_PARTITION_TABLE_OFFSET, len(image))
    except partitions.PartitionTableError as e:
        col.missing("partitions", "Table des partitions", str(e))
        if efuse_encryption or content.region_stats(image[0x8000:0x9000]).get("entropy_bits_per_byte", 0) > 7.5:
            col.warnings.append("Table illisible et zone à forte entropie : la flash est probablement chiffrée.")
        return detail

    detail["partition_table"] = table.to_dict()
    detail["partition_csv"] = table.to_csv()
    col.add("partitions", "pt.offset", "Adresse de la table", f"0x{table.offset:X}", "extrait")
    col.add("partitions", "pt.count", "Nombre de partitions", len(table.partitions), "extrait")
    col.add("partitions", "pt.md5", "Somme MD5 de la table", table.md5_ok, "déduit")
    for p in table.partitions:
        col.add("partitions", f"pt.{p.label}", f"Partition {p.label}",
                f"{p.type}/{p.subtype} à 0x{p.offset:X}, {p.size // 1024} Ko"
                + (" (chiffrée)" if p.encrypted else ""), "extrait")
    for prob in table.problems:
        col.warnings.append(f"Table des partitions : {prob}")
    diffs = partitions.compare_with_reference(table, reference.VENDOR_PARTITIONS)
    detail["partition_diff_vs_vendor"] = diffs
    col.add("partitions", "pt.vs_vendor", "Écart avec la table publiée par le fabricant",
            "aucun" if not diffs else "; ".join(diffs), "déduit")

    regions = {}
    for p in table.partitions:
        data = image[p.offset : p.offset + p.size]
        stats = content.region_stats(data)
        regions[p.label] = stats
    detail["regions"] = regions

    # Applications et partition active
    otas = [p for p in table.partitions if p.type == "app"]
    ota_count = len([p for p in otas if p.subtype.startswith("ota_")])
    od = next(iter(table.by_subtype("data", "ota")), None)
    if od:
        ot = content.parse_otadata(image[od.offset : od.offset + od.size], ota_count)
        detail["otadata"] = ot
        col.add("firmware", "fw.active_slot", "Emplacement OTA actif", ot["active_slot"] or ot["note"], "déduit")
    apps = {}
    for p in otas:
        info = images.parse_image(image[p.offset : p.offset + p.size])
        apps[p.label] = info
        if not info.get("segments") or info.get("error") == "signature d'image 0xE9 absente":
            col.add("firmware", f"fw.{p.label}", f"Application {p.label}", "vide", "extrait")
            continue
        desc = info.get("app_desc") or {}
        col.add("firmware", f"fw.{p.label}", f"Application {p.label}",
                f"{desc.get('project_name', '?')} {desc.get('version', '?')} "
                f"(ESP-IDF {desc.get('idf_ver', '?')}, {desc.get('date', '?')} {desc.get('time', '')})".strip(),
                "extrait", "intégrité : " + ("vérifiée" if info.get("valid") else "NON vérifiée"))
        if desc.get("app_elf_sha256"):
            col.add("firmware", f"fw.{p.label}.elf", f"SHA-256 de l'ELF ({p.label})", desc["app_elf_sha256"], "extrait")
        hints = content.find_hints(image[p.offset : p.offset + info.get("length", p.size)],
                                   reference.FIRMWARE_HINT_PATTERNS)
        info["hints"] = hints
        for cat, hits in hints.items():
            col.add(cat, f"hint.{p.label}.{cat}", f"Indices trouvés dans {p.label}", ", ".join(hits), "déduit",
                    "chaînes présentes dans le binaire : n'indiquent pas l'état du matériel")
    detail["apps"] = apps

    # NVS
    nvs_parts = table.by_subtype("data", "nvs")
    detail["nvs"] = {}
    for p in nvs_parts:
        res = nvs.parse_nvs(image[p.offset : p.offset + p.size])
        detail["nvs"][p.label] = res
        col.add("nvs", f"nvs.{p.label}.ns", f"Espaces de noms NVS ({p.label})", ", ".join(res.namespaces()) or "aucun", "extrait")
        col.add("nvs", f"nvs.{p.label}.count", f"Clés NVS ({p.label})", len(res.entries), "extrait")
        if res.encrypted_suspected or p.encrypted:
            col.warnings.append(f"NVS {p.label} probablement chiffrée : valeurs non interprétables.")
        for prob in res.problems[:20]:
            col.warnings.append(f"NVS {p.label} : {prob}")
        for e in res.entries:
            if e.namespace in ("display", "screen") and "vcom" in e.key.lower():
                col.add("ecran", f"nvs.vcom.{e.key}", f"VCOM en NVS ({e.namespace}/{e.key})", e.value, "extrait")
    if not nvs_parts:
        col.missing("nvs", "Partition NVS", "absente de la table")

    for p in table.by_subtype("data", "coredump"):
        st = regions.get(p.label, {})
        has = st.get("erased_ratio", 1) < 0.99
        col.add("journaux", "coredump.present", "Vidage après plantage (coredump) présent", has, "déduit",
                "analysable hors ligne avec espcoredump et l'ELF du fabricant" if has else "")
    for p in table.by_subtype("data", "phy"):
        col.add("peripheriques", "phy.present", "Calibration radio (phy_init)",
                "présente" if regions.get(p.label, {}).get("erased_ratio", 1) < 0.99 else "vide", "déduit")
    return detail
