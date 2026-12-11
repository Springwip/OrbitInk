"""Hypothèses actuelles d'OrbitInk et informations issues de la documentation.

Rien ici n'a été vérifié sur un appareil. Ces valeurs servent à comparer les
résultats d'extraction aux hypothèses de la branche beta, et à remplir la colonne
« documentation » du rapport quand une information n'est pas lisible.

Sources :
* CloudZao/Metalio-E-INK4-Plus (MIT), commit 6ef40d7 du 2026-12-11 :
  partitions/16m.csv, main/boards/metalio-e-ink4-plus/config.h, tools/vcom/README.md,
  main/business/diagnostics/panel_vcom.cc ;
* docs bêta OrbitInk (docs/metalio-4plus/compatibilite-materielle.md) ;
* esptool 5.7.0 (targets/esp32s31.py).
"""

MIN_ESPTOOL = (5, 7, 0)  # 5.2.0 : cible ROM ; 5.3.0 : stub ; 5.7.0 : variante et PSRAM
MIN_PYTHON = (3, 10)

EXPECTED_CHIP = "ESP32-S31"
EXPECTED_FLASH_SIZE = 16 * 1024 * 1024
S31_BOOTLOADER_OFFSET = 0x2000  # esptool : « First 2 sectors are reserved »
DEFAULT_PARTITION_TABLE_OFFSET = 0x8000
ESPRESSIF_USB_VID = 0x303A
USB_SERIAL_JTAG_PIDS = {0x1001}

# Table du fabricant (partitions/16m.csv).
VENDOR_PARTITIONS = [
    ("nvs", "data", "nvs", 0x9000, 0x4000),
    ("otadata", "data", "ota", 0xD000, 0x2000),
    ("phy_init", "data", "phy", 0xF000, 0x1000),
    ("model", "data", "spiffs", 0x10000, 0x64000),
    ("ota_0", "app", "ota_0", 0x80000, 0x500000),
    ("ota_1", "app", "ota_1", 0x580000, 0x500000),
    ("resources", "data", "spiffs", 0xA80000, 0x64000),
    ("font_data", "data", "0x40", 0xAE4000, 0x500000),
    ("coredump", "data", "coredump", 0xFE4000, 0x10000),
]

# Composants et adresses selon config.h du fabricant (révision 1.4).
DOC_PERIPHERALS = [
    ("ecran", "doc.panel", "Dalle", "E0470A14-AF (ED047TC2), 1216×684, bus parallèle 8 bits, pilote EPDiy"),
    ("ecran", "doc.pmic", "Alimentation de la dalle", "TPS65185, derrière l'expandeur TCA9555"),
    ("ecran", "doc.vcom", "VCOM par défaut du firmware", "-1200 mV (EPD_VCOM_MV), plage admise 1000 à 3000 mV en valeur absolue"),
    ("ecran", "doc.vcom_store", "Stockage de la calibration VCOM",
     "puce Bluetooth « ble_chip », emplacement 470, enregistrement « V1|mV|identifiant dalle »"),
    ("peripheriques", "doc.touch", "Tactile", "FT6336U, I²C 0x38, INT GPIO5, reset TCA9555 P1.2"),
    ("peripheriques", "doc.rtc", "Horloge", "PCF8563, I²C 0x51"),
    ("peripheriques", "doc.gauge", "Jauge batterie", "BQ27220, I²C 0x55"),
    ("peripheriques", "doc.accel", "Accéléromètre", "SC7A20H, I²C 0x19 (0x18 en variante)"),
    ("peripheriques", "doc.expander", "Expandeur", "TCA9555, INT GPIO2 ; P1.0/P1.1 volume, P1.7 marche, P0.3 vibreur"),
    ("peripheriques", "doc.i2c", "Bus I²C partagé", "SDA GPIO0, SCL GPIO1"),
    ("peripheriques", "doc.sd", "microSD", "SDMMC 4 bits, CLK 24, CMD 25, D0–D3 20–23"),
    ("peripheriques", "doc.frontlight", "Éclairage avant", "froid GPIO6, chaud GPIO7, PWM"),
    ("bluetooth", "doc.ble_chip", "Puce Bluetooth séparée",
     "« ble_chip » sur UART, commandes AT (AT+GVER pour la version) ; calibration VCOM persistante dès la version 1.08"),
    ("carte", "doc.hwrev", "Révisions matérielles connues", "1.2, 1.3, 1.4 (XSTL GPIO4 sur 1.3/1.4, MODE GPIO19 sur 1.4)"),
    ("firmware", "doc.vendor_fw", "Firmware constructeur connu", "v2.0.90 (relevé par le fil bêta, à confirmer)"),
    ("flash", "doc.flash", "Flash attendue", "16 Mo (CONFIG_ESPTOOLPY_FLASHSIZE_16MB)"),
    ("psram", "doc.psram", "PSRAM", "activée dans le firmware (CONFIG_SPIRAM=y) ; taille non documentée"),
]

# Mots-clés recherchés dans les images applicatives (résultats « déduits »).
FIRMWARE_HINT_PATTERNS = {
    "ecran": [rb"E0470A14[-A-Z0-9_]*", rb"ED047TC[0-9]", rb"TPS65185", rb"[Vv][Cc][Oo][Mm][ =:]*-?\d{3,4}", rb"epdiy"],
    "bluetooth": [rb"AT\+GVER", rb"ble_chip", rb"V\d+\.\d+[0-9A-Za-z._-]*"],
    "peripheriques": [rb"FT6336U?", rb"BQ27220", rb"PCF8563", rb"SC7A20H?", rb"TCA9555"],
    "carte": [rb"metalio-e-ink4-plus", rb"[Ee]-?[Ii]nk ?4 ?[Pp]lus", rb"HW[_ ]?(?:REV|rev)[^\x00]{0,16}"],
}

# Mots-clés extraits des journaux de démarrage.
BOOTLOG_PATTERNS = [
    ("puce", "log.rom", "Bannière ROM", r"(ESP-ROM:[^\r\n]+)"),
    ("puce", "log.chip_rev", "Révision de puce (journal)", r"chip revision:\s*(v?[0-9.]+)"),
    ("flash", "log.flash_size", "Taille de flash (journal)", r"SPI Flash Size\s*:\s*(\S+)"),
    ("flash", "log.flash_speed", "Fréquence flash (journal)", r"SPI Speed\s*:\s*(\S+)"),
    ("flash", "log.flash_mode", "Mode flash (journal)", r"SPI Mode\s*:\s*(\S+)"),
    ("psram", "log.psram_found", "PSRAM détectée (journal)", r"Found (\d+\s*[MK]B) PSRAM"),
    ("psram", "log.psram_pool", "Réserve PSRAM (journal)", r"Adding pool of (\d+K) of PSRAM"),
    ("firmware", "log.app_version", "Version d'application (journal)", r"App version:\s*([^\r\n]+)"),
    ("firmware", "log.project", "Projet (journal)", r"Project name:\s*([^\r\n]+)"),
    ("firmware", "log.compile", "Date de compilation (journal)", r"Compile time:\s*([^\r\n]+)"),
    ("firmware", "log.idf", "Version ESP-IDF (journal)", r"ESP-IDF:\s*([^\r\n]+)"),
    ("firmware", "log.boot_part", "Partition démarrée (journal)", r"Loaded app from partition at offset (0x[0-9a-fA-F]+)"),
    ("ecran", "log.vcom", "VCOM appliqué (journal)", r"display vcom=(-?\d+) mV"),
    ("ecran", "log.panel", "Écran (journal)", r"panel=(\d+x\d+)"),
    ("bluetooth", "log.bt_version", "Version Bluetooth (journal)", r"AT\+GVER=(V[0-9A-Za-z.\-_+]+)"),
    ("peripheriques", "log.battery", "Batterie (journal)", r"(soc=-?\d+%[^\r\n]*)"),
]
