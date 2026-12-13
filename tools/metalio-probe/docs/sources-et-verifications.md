# Sources et vérifications (11 décembre 2026)

## ESP32-S31 dans esptool et espefuse

Vérifié en installant chaque version publiée sur PyPI et en inspectant son contenu :

| Version esptool | Cible `esp32s31` | eFuses S31 (espefuse) | Stub de lecture rapide | Variante et PSRAM |
| --- | --- | --- | --- | --- |
| 5.0.0, 5.1.0 | non | non | non | non |
| 5.2.0 | oui (ROM seul) | oui | non | non |
| 5.3.0 à 5.6.0 | oui | oui | oui (`stub_flasher/2/esp32s31.json`) | non |
| 5.7.0 | oui | oui | oui | oui (description `ESP32-S31N…RV16/RV32`, PSRAM 16/32 Mo et fabricant lus en eFuse) |

L'outil exige donc **esptool 5.7.0** et l'épingle dans `requirements.txt`.

Points relevés dans `esptool/targets/esp32s31.py` (5.7.0) qui guident l'outil :

- `BOOTLOADER_FLASH_OFFSET = 0x2000` : « les deux premiers secteurs sont réservés ». Le bootloader est cherché à
  0x2000. À comparer avec la procédure beta qui écrit l'image factory à 0x0.
- `USB_SERIAL_JTAG_SUPPORTED`, `USB_OTG_SUPPORTED`, `SECURITY_INFO_SUPPORTED` vrais ; quartz fixé à 40 MHz.
- `get_flash_crypt_config()` n'existe pas sur l'S31 ; le chiffrement se déduit de `SPI_BOOT_CRYPT_CNT`.
- Sans stub, la lecture passe par `READ_FLASH_SLOW` (64 octets par commande), dont la prise en charge par le ROM de
  l'S31 n'est pas confirmée.
- espefuse S31 lit tous les blocs par `READ_REG` ; un essai sur l'émulateur eFuse d'espefuse confirme qu'aucune
  écriture de registre n'a lieu pendant la lecture (test `test_efuse_read_path_performs_no_register_write`).
- Commandes de lecture espefuse disponibles pour l'S31 : `summary`, `dump`, `get-custom-mac`, `calib-info`,
  `check-error`. L'outil utilise directement la bibliothèque, dans la même session que les extractions.

Documentation : <https://docs.espressif.com/projects/esptool/en/latest/esp32s31/index.html> ;
notes de version 5.2.0, 5.3.0 et 5.7.0.

## Fabricant : CloudZao/Metalio-E-INK4-Plus (MIT, commit 6ef40d7)

- `partitions/16m.csv` : table de référence (nvs, otadata, phy_init, model, ota_0, ota_1, resources, font_data,
  coredump) ; `sdkconfig.defaults` : flash 16 Mo, PSRAM activée.
- `main/boards/metalio-e-ink4-plus/config.h` : TPS65185, VCOM par défaut 1200 mV (plage 1000 à 3000 mV),
  broches XSTL GPIO4 (révisions 1.3/1.4), adresses I²C des périphériques.
- `tools/vcom/` et `main/business/diagnostics/panel_vcom.cc` : outil de calibration VCOM du fabricant. Le VCOM est
  stocké dans la **puce Bluetooth séparée** (« ble_chip », emplacement 470, `V1|mV|identifiant`), pas dans la
  flash de l'S31 : la sauvegarde de la flash ne le contient pas. Le firmware répond sur l'USB Serial/JTAG à
  `@VCOM {"id":N,"cmd":"panel.get"}` (lecture) ; la commande d'écriture du même service n'est pas implémentée ici.
  Le service n'est présent que dans un firmware qui l'inclut, et la persistance exige la version 1.08 du module
  Bluetooth.
- `main/boards/common/audio/bluetooth/bluetooth_audio.cc` : version du module Bluetooth obtenue par `AT+GVER`
  sur l'UART interne ; inaccessible depuis l'USB, seulement via le menu de test du firmware.
- Espaces NVS du firmware : `display`, `screen`, `frontlight`, `ui`, `wifi`, `network`, `board` (uuid),
  `factory_test`, `clock`, `audio`, `app_store`, `reader_boot`.

## Autres sources étudiées

- **CrossMux** (0x1abin/crossmux) : firmware multi-appareils (dont la Metalio E-Ink 4 en ESP32-S3). Aucune prise en
  charge de l'S31 ni outil de sauvegarde ; il recommande seulement une sauvegarde intégrale vérifiée avant la
  première installation sur certains appareils.
- **FreeInk SDK** : pas de prise en charge de l'S31 en amont ; le profil 4 Plus d'OrbitInk est un correctif local
  (écrit sur l'ancienne branche beta, aujourd'hui sur `develop`).
- **CrossPoint Reader / CrossInk** : rien de propre au diagnostic de l'S31.
- **Docs bêta OrbitInk** (`docs/metalio-4plus/`) : contrôles à réception et procédure de sauvegarde, que cet outil
  automatise et durcit (double lecture, garde de lecture seule).

## Ce qui reste à confirmer sur l'appareil

- La combinaison de touches du mode téléchargement.
- Le port USB exposé par le firmware constructeur (USB Serial/JTAG ou disque virtuel « Metalio Ink SD » via
  l'USB OTG) et donc la possibilité de capturer ses journaux.
- La présence du service `@VCOM` dans le firmware v2.0.90 livré.
- Le fonctionnement du stub esptool sur la révision réelle de la puce.
