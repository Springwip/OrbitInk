"""Assistant interactif de diagnostic de la Metalio E-Ink 4 Plus (lecture seule)."""

from __future__ import annotations

import argparse
import datetime as dt
import json
import platform
import shutil
import sys
import time
from pathlib import Path

from . import __version__, console, dump, ports, redact, reference, report, restore, safety
from .analysis import bootlog, flash as flash_analysis
from .device import (ConnectError, DeviceError, ExtractionInterrupted, ProtectionError, ReadOnlyDevice,
                     WrongChipError, check_toolchain, sha256_file)
from .facts import Collection

TOOL_DIR = Path(__file__).resolve().parent.parent


class UI:
    """Entrées/sorties de l'assistant ; remplaçable dans les tests."""

    def __init__(self, assume_yes: bool = False, answers: dict | None = None):
        self.assume_yes = assume_yes
        self.answers = answers or {}
        try:
            from rich.console import Console

            self.console = Console(highlight=False)
        except Exception:  # pragma: no cover
            self.console = None

    def say(self, text: str = "", style: str | None = None) -> None:
        if self.console:
            self.console.print(text, style=style, markup=False)
        else:  # pragma: no cover
            print(text)

    def title(self, text: str) -> None:
        self.say("")
        self.say(f"── {text} " + "─" * max(0, 60 - len(text)), "bold cyan")

    def ok(self, text):
        self.say(f"✔ {text}", "green")

    def warn(self, text):
        self.say(f"⚠ {text}", "yellow")

    def err(self, text):
        self.say(f"✖ {text}", "bold red")

    def ask(self, key: str, question: str, default: str = "") -> str:
        if key in self.answers:
            return str(self.answers[key])
        if self.assume_yes:
            return default
        suffix = f" [{default}]" if default else ""
        try:
            val = input(f"{question}{suffix} : ").strip()
        except EOFError:
            return default
        return val or default

    def confirm(self, key: str, question: str, default: bool = True) -> bool:
        if key in self.answers:
            return bool(self.answers[key])
        if self.assume_yes:
            return default
        d = "O/n" if default else "o/N"
        try:
            val = input(f"{question} ({d}) : ").strip().lower()
        except EOFError:
            return default
        if not val:
            return default
        return val in ("o", "oui", "y", "yes")

    def progress(self, label: str, total: int):
        return _Progress(self, label, total)


class _Progress:
    def __init__(self, ui: UI, label: str, total: int):
        self.ui, self.label, self.total = ui, label, total
        self._rich = None
        if ui.console and not ui.assume_yes and sys.stdout.isatty():
            from rich.progress import BarColumn, DownloadColumn, Progress, TimeRemainingColumn, TransferSpeedColumn

            self._rich = Progress("[progress.description]{task.description}", BarColumn(), DownloadColumn(),
                                  TransferSpeedColumn(), TimeRemainingColumn(), console=ui.console)
        self._last = -1

    def __enter__(self):
        if self._rich:
            self._rich.start()
            self._task = self._rich.add_task(self.label, total=self.total)
        return self

    def update(self, done: int, total: int | None = None):
        if self._rich:
            self._rich.update(self._task, completed=done)
            return
        pct = int(done * 100 / (total or self.total or 1))
        if pct // 10 != self._last // 10:
            self.ui.say(f"  {self.label} : {pct} %")
            self._last = pct

    def __exit__(self, *exc):
        if self._rich:
            self._rich.stop()
        return False


# ---------------------------------------------------------------------------

def default_output_root() -> Path:
    return Path.home() / "Documents" / "metalio-probe"


def check_output_dir(path: Path) -> None:
    """Refuse un dossier de sortie dans l'outil ou dans un dépôt Git."""
    path = path.resolve()
    if path == TOOL_DIR or TOOL_DIR in path.parents:
        raise SystemExit(f"Dossier de sortie refusé : {path} est dans l'outil (dépôt Git public).")
    for parent in [path, *path.parents]:
        if (parent / ".git").exists():
            raise SystemExit(f"Dossier de sortie refusé : {path} est dans le dépôt Git {parent}. "
                             "Les données extraites ne doivent jamais être versionnées.")


def make_layout(root: Path, stamp: str) -> Path:
    out = root / f"metalio-4plus-{stamp}"
    for sub in ("brut", "rapports", "partage", "restauration"):
        (out / sub).mkdir(parents=True, exist_ok=True)
    (out / "LISEZMOI.txt").write_text(
        "Dossier produit par metalio-probe (lecture seule).\n\n"
        "brut/          NE PAS PARTAGER : sauvegardes intégrales, eFuses, NVS complète, journaux bruts.\n"
        "rapports/      rapport complet (contient des identifiants : usage personnel).\n"
        "partage/       rapport expurgé, destiné à être transmis pour analyse.\n"
        "restauration/  procédure manuelle de restauration du firmware constructeur.\n\n"
        "Conserver ce dossier en deux endroits. Ne jamais le placer dans un dépôt Git.\n",
        encoding="utf-8",
    )
    return out


def collect_manual(ui: UI, col: Collection) -> None:
    ui.title("Observations préalables (facultatives, Entrée pour passer)")
    ui.say("Relevez-les sur l'appareil allumé avec son firmware d'origine, avant de le brancher.")
    q = [
        ("firmware", "obs.fw_version", "Version du firmware affichée (écran « À propos »)", False),
        ("carte", "hwrev.observed", "Révision matérielle lue sur la carte ou l'emballage (1.2, 1.3, 1.4)", False),
        ("ecran", "obs.panel_label", "Étiquette de la dalle (ex. E0470A14-AF_… -1.38)", False),
        ("ecran", "obs.black_depth", "Réglages > Écran : valeur « Black depth » (ex. -1380mv)", False),
        ("bluetooth", "obs.bt_version", "Menu de test : version du module Bluetooth", False),
        ("peripheriques", "obs.battery", "Menu de test : niveau et tension batterie", False),
        ("peripheriques", "obs.touch", "Menu de test : tactile fonctionnel aux quatre coins (oui/non)", False),
        ("carte", "obs.serial", "Numéro de série de l'étiquette", True),
    ]
    for cat, key, label, sensitive in q:
        v = ui.ask(key, f"  {label}")
        if v:
            col.add(cat, key, label, v, "observation manuelle", sensitive=sensitive)


def add_doc_facts(col: Collection) -> None:
    for cat, key, label, value in reference.DOC_PERIPHERALS:
        col.add(cat, key, label, value, "documentation", "CloudZao/Metalio-E-INK4-Plus, non vérifié sur l'appareil")


def choose_port(ui: UI, args) -> str:
    if args.port:
        return ports.validate_port(args.port)
    ui.title("Détection du port USB série")
    ui.say("Branchez la liseuse au Mac avec un câble USB-C de données (pas seulement de charge).")
    ui.say("Si le disque « Metalio Ink SD » apparaît dans le Finder, éjectez-le.")
    for attempt in range(1, 61):
        found = ports.list_ports()
        cand = ports.pick_candidate(found)
        if cand:
            ui.ok(f"Port détecté : {cand.label()}")
            if ui.confirm("port.ok", "Utiliser ce port ?", True):
                return cand.device
        if found:
            ui.say("Ports disponibles :")
            for i, p in enumerate(found, 1):
                ui.say(f"  {i}. {p.label()}")
            choice = ui.ask("port.choice", "Numéro du port (Entrée pour rechercher à nouveau)")
            if choice.isdigit() and 1 <= int(choice) <= len(found):
                return found[int(choice) - 1].device
        else:
            ui.warn("Aucun port série. Vérifiez le câble, puis appuyez sur Entrée.")
            if ui.assume_yes:
                raise SystemExit("Aucun port série détecté.")
            ui.ask("port.retry", "Entrée pour réessayer")
        time.sleep(0.5)
    raise SystemExit("Aucun port retenu.")


DOWNLOAD_MODE_HELP = [
    "Passage manuel en mode téléchargement (combinaison à confirmer à réception) :",
    "  1. Éteignez complètement la liseuse (appui long sur le bouton marche).",
    "  2. Maintenez le bouton BOOT (GPIO61, bouton « valider ») enfoncé.",
    "  3. Allumez la liseuse ou rebranchez le câble, toujours BOOT enfoncé.",
    "  4. Relâchez BOOT après deux secondes. L'écran ne change pas : c'est normal,",
    "     le ROM de la puce attend les commandes sans lancer le firmware.",
]


def connect(ui: UI, port: str, args, connector=ReadOnlyDevice.connect) -> ReadOnlyDevice:
    ui.title("Connexion au chargeur ROM de l'ESP32-S31")
    ui.say("Tentative automatique : la puce redémarre dans son ROM, le firmware n'est pas lancé.")
    modes = ["default-reset", "no-reset"]
    last = None
    for mode in modes:
        if mode == "no-reset":
            for line in DOWNLOAD_MODE_HELP:
                ui.say(line)
            if not ui.confirm("connect.manual", "La liseuse est-elle en mode téléchargement ?", True):
                break
        try:
            dev = connector(port, connect_mode=mode, attempts=args.tentatives)
            ui.ok(f"Puce ESP32-S31 connectée ({'automatique' if mode != 'no-reset' else 'manuel'}).")
            return dev
        except WrongChipError:
            raise
        except ConnectError as e:
            last = e
            ui.warn(str(e))
    raise ConnectError(str(last) if last else "connexion abandonnée")


def _psram_text(info: dict) -> str | None:
    feats = info.get("features") or []
    for f in feats:
        if "PSRAM" in f:
            return f
    return None


def read_identity(ui: UI, dev: ReadOnlyDevice, col: Collection, detail: dict) -> None:
    ui.title("Identification de la puce et sécurité")
    info = dev.chip_info()
    detail["puce"] = info
    col.add("puce", "chip.description", "Puce", info.get("description"), "extrait")
    col.add("puce", "chip.revision", "Révision de la puce", f"v{info.get('major_rev')}.{info.get('minor_rev')}", "extrait")
    col.add("puce", "chip.pkg", "Version de boîtier (eFuse)", info.get("pkg_version"), "extrait")
    col.add("puce", "chip.features", "Fonctions déclarées", ", ".join(info.get("features") or []), "extrait")
    col.add("puce", "chip.crystal", "Quartz", f"{info.get('crystal_mhz')} MHz", "extrait")
    col.add("puce", "chip.mac", "Adresse MAC de base", info.get("mac"), "extrait", sensitive=True)
    col.add("puce", "chip.usb", "Connexion par USB Serial/JTAG intégré", info.get("usb_serial_jtag"), "extrait")
    ps = _psram_text(info)
    if ps:
        col.add("psram", "chip.psram_text", "PSRAM intégrée (eFuse)", ps, "extrait")
    col.add("psram", "chip.psram_vendor", "Fabricant de la PSRAM (eFuse)", info.get("psram_vendor") or "non indiqué", "extrait")
    if info.get("psram_cap") == 0:
        col.missing("psram", "PSRAM externe",
                    "aucune PSRAM intégrée selon les eFuses ; une PSRAM externe ne se lit que dans le journal de démarrage")
    for k, v in (info.get("_erreurs") or {}).items():
        col.missing("puce", k, v)
    ui.ok(f"{info.get('description')} · MAC masquée dans le rapport partagé")

    si = dev.security_info() or {}
    detail["security_info"] = si
    flags = si.get("parsed_flags", {})
    col.add("securite", "sec.secure_download", "Mode téléchargement sécurisé", dev.secure_download_mode, "extrait")
    col.add("securite", "sec.secure_boot_rom", "Secure Boot (ROM)", flags.get("SECURE_BOOT_EN"), "extrait")
    col.add("securite", "sec.jtag", "JTAG désactivé (logiciel/matériel)",
            f"{flags.get('SOFT_DIS_JTAG')} / {flags.get('HARD_DIS_JTAG')}", "extrait")
    if "flash_crypt_cnt" in si:
        cnt = si["flash_crypt_cnt"]
        col.add("securite", "sec.crypt_cnt", "Compteur SPI_BOOT_CRYPT_CNT", cnt, "extrait")
        col.add("securite", "sec.flash_encryption", "Chiffrement de la flash actif", bin(cnt).count("1") % 2 == 1, "déduit",
                "actif si le nombre de bits à 1 est impair")
    col.add("securite", "sec.secure_boot", "Secure Boot actif", flags.get("SECURE_BOOT_EN"), "extrait")
    if dev.secure_download_mode:
        ui.err("Mode téléchargement sécurisé : la flash et les eFuses ne peuvent pas être lus par USB.")


def read_efuses(ui: UI, dev: ReadOnlyDevice, col: Collection, detail: dict, raw: Path) -> None:
    ui.title("Lecture des eFuses (lecture seule)")
    try:
        ef = dev.efuses()
    except ProtectionError as e:
        col.missing("securite", "eFuses", str(e))
        ui.warn(str(e))
        return
    except safety.ReadOnlyViolation:
        raise
    except Exception as e:
        col.missing("securite", "eFuses", f"lecture impossible : {e}")
        col.errors.append(f"eFuses : {e}")
        ui.warn(f"eFuses illisibles : {e}")
        return
    detail["efuses"] = ef
    (raw / "efuses.json").write_text(json.dumps(ef, indent=2, ensure_ascii=False, default=str), encoding="utf-8")
    by = {f["name"]: f for f in ef["fields"]}

    def val(n):
        return by.get(n, {}).get("value")

    for name, label in [
        ("SECURE_BOOT_EN", "Secure Boot (eFuse)"),
        ("SPI_BOOT_CRYPT_CNT", "SPI_BOOT_CRYPT_CNT (eFuse)"),
        ("DIS_DOWNLOAD_MODE", "Mode téléchargement désactivé"),
        ("ENABLE_SECURITY_DOWNLOAD", "Téléchargement sécurisé imposé"),
        ("DIS_USB_SERIAL_JTAG_DOWNLOAD_MODE", "Téléchargement par USB Serial/JTAG désactivé"),
        ("DIS_DOWNLOAD_MANUAL_ENCRYPT", "Chiffrement manuel désactivé"),
        ("SECURE_VERSION", "Version de sécurité (anti-retour)"),
        ("WR_DIS", "Masque de protection en écriture"),
        ("RD_DIS", "Masque de protection en lecture"),
        ("WAFER_VERSION_MAJOR", "Révision majeure du wafer"),
        ("WAFER_VERSION_MINOR", "Révision mineure du wafer"),
        ("BLK_VERSION_MAJOR", "Version du bloc de calibration"),
        ("PSRAM_CAP", "Capacité PSRAM (code eFuse)"),
        ("PSRAM_VENDOR", "Fabricant PSRAM (code eFuse)"),
        ("FLASH_TYPE", "Type de flash (eFuse)"),
    ]:
        if name in by:
            cat = "securite" if name not in ("WAFER_VERSION_MAJOR", "WAFER_VERSION_MINOR", "BLK_VERSION_MAJOR") else "puce"
            cat = "psram" if name.startswith("PSRAM") else ("flash" if name == "FLASH_TYPE" else cat)
            col.add(cat, f"efuse.{name}", label, val(name), "extrait")
    purposes = [val(f"KEY_PURPOSE_{i}") for i in range(6) if f"KEY_PURPOSE_{i}" in by]
    col.add("securite", "sec.key_purposes", "Usages des blocs de clés", ", ".join(map(str, purposes)), "extrait")
    unreadable = [b["name"] for b in ef["blocks"] if not b["readable"]]
    if unreadable:
        col.add("securite", "sec.read_protected", "Blocs protégés en lecture", ", ".join(unreadable), "extrait")
    ui.ok(f"{len(ef['fields'])} champs eFuse lus, aucun registre écrit.")


def read_flash_identity(ui: UI, dev: ReadOnlyDevice, col: Collection, detail: dict) -> int | None:
    ui.title("Mémoire flash")
    ok, msg = dev.start_stub()
    (ui.ok if ok else ui.warn)(f"Stub : {msg}")
    col.step("Chargement du stub en RAM", "ok" if ok else "échec", msg)
    dev.attach_flash()
    fi = dev.flash_info()
    detail["flash"] = fi
    col.add("flash", "flash.jedec", "Identifiant JEDEC", fi["jedec_id"], "extrait")
    col.add("flash", "flash.vendor", "Fabricant de la flash", f"{fi['manufacturer']} ({fi['manufacturer_id']})", "déduit")
    col.add("flash", "flash.size_bytes", "Taille de la flash", fi.get("size_bytes"), "déduit", "selon l'octet de capacité JEDEC")
    if fi.get("status_registers") is not None:
        col.add("flash", "flash.status", "Registres d'état", fi["status_registers"], "extrait")
        col.add("flash", "flash.bp", "Bits de protection en écriture (BP)", fi["block_protect_bits"], "extrait")
    if fi.get("sfdp_signature_ok"):
        col.add("flash", "flash.sfdp", "SFDP", f"révision {fi['sfdp_revision']}, {fi['sfdp_param_headers']} en-têtes", "extrait")
    else:
        col.missing("flash", "SFDP", fi.get("sfdp_error", "signature absente"))
    ui.ok(f"Flash {fi['manufacturer']} {fi['jedec_id']}, {((fi.get('size_bytes') or 0) // (1024 * 1024))} Mo")
    return fi.get("size_bytes")


def run_dumps(ui: UI, dev: ReadOnlyDevice, col: Collection, detail: dict, raw: Path, size: int) -> tuple:
    ui.title("Double extraction intégrale de la flash")
    ui.say("Deux lectures complètes dans la même session, sans redémarrage du firmware entre elles.")
    results = []
    for n in (1, 2):
        path = raw / f"flash-complete-{n}.bin"
        with ui.progress(f"Extraction {n}/2", size) as pr:
            res = dump.dump_once(dev, size, path, pr.update)
        ui.ok(f"Extraction {n} : SHA-256 {res.sha256[:16]}… en {res.seconds:.0f} s")
        col.step(f"Extraction {n}", "ok", res.sha256)
        results.append(res)
    chip_md5 = None
    try:
        chip_md5 = dev.flash_md5(0, size)
    except safety.ReadOnlyViolation:
        raise
    except Exception as e:
        col.warnings.append(f"MD5 calculé par la puce indisponible : {e}")
    ver = dump.verify(results[0], results[1], chip_md5)
    detail["sauvegardes"] = {"extractions": [r.to_dict() for r in results], "verification": ver.to_dict()}
    col.add("sauvegarde", "backup.identical", "Deux extractions identiques", ver.identical, "déduit")
    col.add("sauvegarde", "backup.sha256", "SHA-256 de la sauvegarde", results[0].sha256, "déduit")
    col.add("sauvegarde", "backup.chip_md5", "MD5 calculé par la puce concorde", ver.chip_md5_ok, "extrait")
    if ver.identical:
        ui.ok("Les deux extractions sont identiques.")
    else:
        ui.err(f"Les extractions diffèrent (premiers secteurs : {', '.join(ver.differing_sectors[:5])}).")
        col.errors.append("Extractions différentes : sauvegarde NON fiable, refaire l'extraction.")
    return results, ver


def capture_runtime(ui: UI, dev: ReadOnlyDevice | None, port: str, col: Collection, detail: dict, raw: Path, args,
                    opener=None) -> None:
    ui.title("Journaux de démarrage et VCOM (facultatif)")
    ui.say("La liseuse va redémarrer sur son firmware d'origine, qui s'exécutera normalement.")
    ui.say("Rien n'est écrit par l'outil ; le firmware, lui, peut mettre à jour ses propres données (NVS).")
    if not ui.confirm("runtime.go", "Redémarrer et écouter le port série ?", True):
        col.missing("journaux", "Journal de démarrage", "étape refusée par l'utilisateur")
        return
    if dev is not None:
        try:
            dev.reboot_to_firmware()
        except Exception as e:
            ui.warn(f"Redémarrage automatique impossible ({e}). Redémarrez la liseuse à la main.")
        dev.close()
    ser = None
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        try:
            ser = console.open_passive(port, opener)
            break
        except Exception:
            time.sleep(0.5)
    if ser is None:
        col.missing("journaux", "Journal de démarrage", "port série absent après redémarrage (le firmware "
                    "a peut-être basculé l'USB en disque « Metalio Ink SD »)")
        ui.warn("Port série introuvable après redémarrage.")
        return
    try:
        ui.say(f"Écoute pendant {args.duree_journal} s…")
        text = console.capture(ser, args.duree_journal)
        (raw / "journal-demarrage.log").write_text(text, encoding="utf-8")
        found = bootlog.analyse_bootlog(text, col)
        detail["journal_demarrage"] = {"lignes": found.get("line_count"), "erreurs": found.get("error_lines"),
                                       "texte": text[-20000:]}
        if not text.strip():
            col.missing("journaux", "Journal de démarrage",
                        "aucun texte reçu : le firmware n'écrit peut-être pas sur l'USB Serial/JTAG")
        if ui.confirm("runtime.vcom", "Demander au firmware la calibration VCOM (requête de lecture panel.get) ?", True):
            reply, txt = console.query_vcom(ser)
            (raw / "vcom-reponse.txt").write_text(txt, encoding="utf-8")
            if reply:
                detail["vcom"] = reply
                (raw / "vcom.json").write_text(json.dumps(reply, indent=2), encoding="utf-8")
                col.add("ecran", "vcom.mv", "VCOM calibré (puce Bluetooth)", reply.get("vcom_mv"), "extrait",
                        f"réponse « {reply.get('code')} » du service @VCOM du firmware constructeur")
                col.add("ecran", "vcom.applied", "VCOM appliqué par le firmware", reply.get("applied_mv"), "extrait")
                col.add("ecran", "vcom.panel", "Identifiant de la dalle", reply.get("panel_id"), "extrait")
                col.add("carte", "vcom.board", "Modèle de carte déclaré", reply.get("board_model"), "extrait")
                col.add("carte", "vcom.mac", "MAC Wi-Fi STA", reply.get("device_mac"), "extrait", sensitive=True)
                ui.ok(f"VCOM : {reply.get('vcom_mv')} mV, dalle {reply.get('panel_id')}")
            else:
                col.missing("ecran", "VCOM et identifiant de dalle",
                            "pas de réponse @VCOM : service absent de ce firmware ou puce Bluetooth non prête")
    finally:
        ser.close()


def finalize(ui: UI, out: Path, col: Collection, detail: dict, meta: dict, dumps: list, port: str) -> dict:
    raw = out / "brut"
    if "partition_csv" in detail:
        (out / "rapports" / "partitions.csv").write_text(detail["partition_csv"], encoding="utf-8")
    nvs_objs = detail.pop("nvs", {}) or {}
    if nvs_objs:
        full_nvs = {k: v.to_dict(with_values=True) for k, v in nvs_objs.items()}
        (raw / "nvs-complet.json").write_text(json.dumps(full_nvs, indent=2, ensure_ascii=False, default=str), encoding="utf-8")
        # Le rapport complet garde les valeurs utiles mais jamais celles dont le nom évoque un secret.
        detail["nvs"] = {k: {**v, "entries": [redact.mask_secret_nvs_entry(e) for e in v["entries"]]}
                         for k, v in full_nvs.items()}
    sums = {}
    for f in sorted(raw.iterdir()):
        if f.is_file() and f.suffix in (".bin", ".json", ".log", ".txt"):
            sums[f.name] = sha256_file(f)
    if sums:
        dump.write_checksums(raw / "SHA256SUMS", sums)
    col.add("sauvegarde", "files.raw", "Fichiers bruts", ", ".join(sorted(sums)), "déduit")
    unavailable_always(col)
    col.recommendations = report.recommendations(col, detail)
    detail["garde_lecture_seule"] = safety.STATE.summary()
    paths = report.write_reports(out, col, detail, meta)
    if dumps:
        d = dumps[0]
        paths["restauration"] = restore.write_procedure(
            out, dump_name=d.path.name, dump_size=d.size, dump_sha256=d.sha256, port=port, date=meta["date"],
            chip_description=col.get("chip.description", ""), secure_boot=col.get("sec.secure_boot"),
            flash_encryption=col.get("sec.flash_encryption"))
    return paths


def unavailable_always(col: Collection) -> None:
    """Ce qu'aucun accès USB en mode téléchargement ne peut lire."""
    have = {f.key for f in col.facts}
    items = [
        ("ecran", "Registres du TPS65185 (VCOM programmé, tensions)", "uniquement par I²C depuis un firmware en marche", "vcom.mv"),
        ("peripheriques", "Version du micrologiciel du tactile FT6336U", "uniquement par I²C depuis un firmware en marche", None),
        ("peripheriques", "État de l'horloge PCF8563", "uniquement par I²C depuis un firmware en marche", None),
        ("peripheriques", "Jauge BQ27220 (capacité, cycles, santé)", "uniquement par I²C ; voir le menu de test du firmware", "obs.battery"),
        ("peripheriques", "Accéléromètre SC7A20H", "uniquement par I²C depuis un firmware en marche", None),
        ("bluetooth", "Version du module Bluetooth", "connue seulement du firmware (AT+GVER) ; lire le menu de test", "obs.bt_version"),
        ("carte", "Révision matérielle de la carte", "aucun registre ne la contient ; lecture visuelle de la carte", "hwrev.observed"),
    ]
    for cat, label, reason, covered_by in items:
        if covered_by and (covered_by in have or col.get(f"log.{covered_by}") is not None):
            continue
        col.missing(cat, label, reason)


def run_wizard(args, ui: UI | None = None, connector=ReadOnlyDevice.connect, opener=None) -> int:
    ui = ui or UI(assume_yes=args.oui)
    safety.install_network_guard()
    safety.install_esptool_guard()
    safety.reset_state()
    col = Collection()
    detail: dict = {}
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    meta = {"date": dt.datetime.now().astimezone().isoformat(timespec="seconds"),
            "mode": "SIMULATION (données inventées)" if getattr(args, "simulation", False) else "appareil",
            "outil": {"python": platform.python_version(), "systeme": f"{platform.system()} {platform.release()}"}}
    try:
        import esptool

        meta["outil"]["esptool"] = esptool.__version__
    except Exception:
        pass

    ui.title(f"metalio-probe {__version__} · diagnostic en lecture seule")
    ui.warn("Outil jamais validé sur une Metalio 4 Plus physique : premier usage réel = cette exécution.")
    ui.say("Aucune écriture n'est possible : flash, eFuses, partitions, VCOM et Bluetooth restent intacts.")
    ui.say("Aucune donnée n'est envoyée sur le réseau.")

    problems = check_toolchain()
    for p in problems:
        ui.err(p)
    if problems:
        return 2
    root = Path(args.sortie).expanduser() if args.sortie else default_output_root()
    root.mkdir(parents=True, exist_ok=True)
    check_output_dir(root)
    free = shutil.disk_usage(root).free
    if free < 128 * 1024 * 1024:
        ui.err(f"Espace disque insuffisant dans {root} ({free // (1024 * 1024)} Mo libres, 128 Mo requis).")
        return 2
    out = make_layout(root, stamp)
    raw = out / "brut"
    ui.ok(f"Dossier de sortie : {out}")
    col.step("Contrôle préalable", "ok", f"Python {platform.python_version()}, esptool {meta['outil'].get('esptool')}")

    add_doc_facts(col)
    collect_manual(ui, col)

    dumps: list = []
    port = ""
    dev = None
    code = 0
    try:
        port = choose_port(ui, args)
        dev = connect(ui, port, args, connector)
        col.step("Connexion", "ok", "ESP32-S31 en mode téléchargement")
        read_identity(ui, dev, col, detail)
        (raw / "puce.json").write_text(json.dumps({"puce": detail.get("puce"), "securite": detail.get("security_info")},
                                                  indent=2, ensure_ascii=False, default=str), encoding="utf-8")
        if dev.secure_download_mode:
            col.missing("flash", "Sauvegarde intégrale", "mode téléchargement sécurisé : lecture refusée par le ROM")
            col.step("Extraction", "impossible", "protection matérielle")
        else:
            read_efuses(ui, dev, col, detail, raw)
            size = read_flash_identity(ui, dev, col, detail)
            if not size:
                ui.warn("Taille de flash non reconnue.")
                if ui.confirm("flash.assume16", "Lire 16 Mo (valeur du fabricant) ?", False):
                    size = reference.EXPECTED_FLASH_SIZE
            if size:
                dumps, ver = run_dumps(ui, dev, col, detail, raw, size)
                ui.title("Analyse hors ligne")
                image = dumps[0].path.read_bytes()
                (raw / "table-partitions.bin").write_bytes(image[0x8000:0x9000])
                detail.update(flash_analysis.analyse_flash(image, col, col.get("sec.flash_encryption")))
                col.step("Analyse", "ok", f"{len(col.facts)} informations")
                ui.ok("Table des partitions, bootloader, applications et NVS analysés.")
            else:
                col.missing("flash", "Sauvegarde intégrale", "taille de flash inconnue")
        if not args.sans_journal:
            capture_runtime(ui, dev, port, col, detail, raw, args, opener)
            dev = None
    except safety.ReadOnlyViolation as e:
        ui.err(str(e))
        col.errors.append(str(e))
        col.step("Garde de lecture seule", "arrêt", str(e))
        code = 3
    except WrongChipError as e:
        ui.err(str(e))
        col.errors.append(str(e))
        code = 4
    except (ConnectError, ExtractionInterrupted, ProtectionError, DeviceError) as e:
        ui.err(str(e))
        col.errors.append(str(e))
        col.step("Arrêt", "erreur", str(e))
        code = 5
    except KeyboardInterrupt:
        ui.err("Interrompu par l'utilisateur.")
        col.errors.append("Interrompu par l'utilisateur.")
        code = 130
    finally:
        if dev is not None:
            dev.close()

    paths = finalize(ui, out, col, detail, meta, dumps, port)
    ui.title("Rapport final")
    for k, p in paths.items():
        ui.say(f"  {k:<14} {p}")
    ui.say("")
    ui.say(f"À partager : {paths['expurge_md']}")
    ui.say(f"À NE PAS partager : {raw}")
    return code


def run_offline(args, ui: UI | None = None) -> int:
    """Réanalyse un fichier de sauvegarde déjà extrait (aucun appareil)."""
    ui = ui or UI(assume_yes=True)
    safety.install_network_guard()
    src = Path(args.analyser).expanduser()
    root = Path(args.sortie).expanduser() if args.sortie else src.parent.parent / "reanalyses"
    root.mkdir(parents=True, exist_ok=True)
    check_output_dir(root)
    out = make_layout(root, dt.datetime.now().strftime("%Y%m%d-%H%M%S"))
    col = Collection()
    add_doc_facts(col)
    image = src.read_bytes()
    detail = flash_analysis.analyse_flash(image, col)
    col.add("sauvegarde", "backup.sha256", "SHA-256 du fichier analysé", sha256_file(src), "déduit")
    meta = {"date": dt.datetime.now().astimezone().isoformat(timespec="seconds"), "mode": "analyse hors ligne"}
    paths = finalize(ui, out, col, detail, meta, [], "")
    ui.ok(f"Rapport : {paths['rapport_md']}")
    return 0


def run_simulation(args) -> int:
    """Démonstration complète contre un appareil simulé (données inventées)."""
    from . import simulation

    sim_port = simulation.FakeS31Port()
    ui = UI(assume_yes=args.oui)
    ui.warn("MODE SIMULATION : appareil et données inventés, aucun port réel n'est ouvert.")

    def connector(_port, connect_mode="no-reset", attempts=1):
        return ReadOnlyDevice.connect(sim_port, connect_mode="no-reset", attempts=1)

    args.port = args.port or "simulation"
    args.duree_journal = min(args.duree_journal, 1)
    meta_code = run_wizard(args, ui, connector=connector, opener=lambda _p: simulation.FakeFirmwareSerial())
    return meta_code


def parse_args(argv=None):
    p = argparse.ArgumentParser(prog="metalio-probe", description="Diagnostic en lecture seule de la Metalio E-Ink 4 Plus.")
    p.add_argument("--port", help="port série (ex. /dev/cu.usbmodem1101) ; détecté sinon")
    p.add_argument("--sortie", help=f"dossier racine des résultats (défaut : {default_output_root()})")
    p.add_argument("--oui", action="store_true", help="répondre par défaut à toutes les questions")
    p.add_argument("--tentatives", type=int, default=5, help="tentatives de connexion par méthode")
    p.add_argument("--duree-journal", type=int, default=25, help="secondes d'écoute du journal de démarrage")
    p.add_argument("--sans-journal", action="store_true", help="ne pas redémarrer la liseuse après les extractions")
    p.add_argument("--simulation", action="store_true", help="démonstration sur un appareil simulé")
    p.add_argument("--analyser", metavar="SAUVEGARDE.bin", help="analyser hors ligne une sauvegarde existante")
    p.add_argument("--version", action="version", version=f"metalio-probe {__version__}")
    return p.parse_args(argv)


def main(argv=None) -> int:
    args = parse_args(argv)
    if args.analyser:
        return run_offline(args)
    if args.simulation:
        return run_simulation(args)
    return run_wizard(args)


if __name__ == "__main__":  # pragma: no cover
    sys.exit(main())
