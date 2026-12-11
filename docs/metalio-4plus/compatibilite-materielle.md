# Compatibilité matérielle

Source des caractéristiques : projet du fabricant [CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus)
(licence MIT, ESP-IDF 6.1). Rien n'a encore été vérifié sur un appareil réel.

Légende : ✅ fait et vérifié en logiciel · 🟡 en cours ou provisoire · ⬜ pas commencé · ➖ hors périmètre.

| Composant | Détail | État | Vérifié par |
| --- | --- | --- | --- |
| SoC ESP32-S31 | RISC-V 2×320 MHz, 512 Ko SRAM, PSRAM octale | ✅ compile et lie | build `metalio_eink4plus` |
| Chaîne de build | pioarduino 61.04.00, Arduino-ESP32 4.0, ESP-IDF 6.1, mbedTLS 4 | ✅ | build complet |
| Dalle ED047TC2 1216×684 (4,7", 297 ppi) | bus parallèle 8 bits GPIO8–15, EPDiy | 🟡 profil provisoire SSD1677, pilote EPDiy à écrire | — |
| PMIC TPS65185 | derrière l'expandeur TCA9555 | ⬜ | — |
| Interface à 1216×684 | polices, marges, icônes, listes, menus | ✅ au simulateur | galerie (9 écrans) |
| Images de livres > 64 Ko de framebuffer | | ✅ corrigé (index 32 bits) | simulateur, comparaison X4 Pro |
| Tactile FT6336U | I²C 0x38, INT GPIO5 | 🟡 capacité activée, broches à confirmer | — |
| Carte microSD | SDMMC 4 bits, GPIO20–25 | 🟡 transport SDMMC existant, broches à configurer | — |
| Éclairage avant | froid GPIO6, chaud GPIO7 | ⬜ | — |
| Jauge batterie BQ27220 | I²C | ⬜ | — |
| Horloge PCF8563 | I²C | ⬜ | — |
| Accéléromètre SC7A20H | rotation auto | ⬜ | — |
| Vibreur | TCA9555 P0.3 | ⬜ | — |
| Boutons | BOOT GPIO61, POWER TCA9555 P1.7 | ⬜ | — |
| Wi-Fi | intégré à l'S31 | ✅ compile | build |
| Veille profonde | pas de maintien individuel des broches sur l'S31 | 🟡 isolation de remplacement compilée | — |
| USB haute vitesse (clé USB) | OTG HS UTMI, GPIO36 sélectionne le chemin | ⬜ désactivé | — |
| Audio | — | ➖ (lecteur de livres audio prévu plus tard) | — |

## EEGO Reader A4

Aucun changement de prise en charge. Le build `eego_a4` reste sur pioarduino 55.03.311. Les changements d'interface
du 4 Plus sont neutres pour lui : mêmes tailles de sections text/data/bss avant et après.
