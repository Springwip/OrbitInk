# Compatibilité matérielle

Source des caractéristiques : projet du fabricant [CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus)
(licence MIT, ESP-IDF 6.1). Rien n'a encore été vérifié sur un appareil réel.

Légende : ✅ fait et vérifié en logiciel · 🟡 en cours ou provisoire · ⬜ pas commencé · ➖ hors périmètre.

| Composant | Détail | État | Vérifié par |
| --- | --- | --- | --- |
| SoC ESP32-S31 | RISC-V 2×320 MHz, 512 Ko SRAM, PSRAM octale | ✅ compile et lie | build `metalio_eink4plus` |
| Chaîne de build | pioarduino 61.04.00, Arduino-ESP32 4.0, ESP-IDF 6.1, mbedTLS 4 | ✅ | build complet |
| Dalle 1216×684 (4,7", 297 ppi ; « E0470A14-AF » selon le fabricant) | bus parallèle 8 bits GPIO8–15, EPDiy | 🟡 pilote EPDiy du SDK FreeInk compilé et lié, noir et blanc, gris éteints, jamais essayé avec OrbitInk | build |
| PMIC TPS65185 | derrière l'expandeur TCA9555, bus I²C partagé | 🟡 compilé (code du fabricant) | build |
| Interface à 1216×684 | polices, marges, icônes, listes, menus | ✅ au simulateur | galerie (9 écrans) |
| Images de livres > 64 Ko de framebuffer | | ✅ corrigé (index 32 bits) | simulateur, comparaison avec un profil de référence |
| Tactile FT6336U | I²C 0x38, INT GPIO5, reset sur l'expandeur P1.2 | 🟡 dans le profil, axes à confirmer | build |
| Carte microSD | SDMMC 4 bits, CLK 24, CMD 25, D0–D3 20–23 | 🟡 dans le profil | build |
| Éclairage avant | froid GPIO6, chaud GPIO7, PWM 20 kHz | 🟡 dans le profil | build |
| Jauge batterie BQ27220 | I²C 0x55 | 🟡 dans le profil | build |
| Horloge PCF8563 | I²C 0x51 | 🟡 dans le profil | build |
| Accéléromètre SC7A20H | I²C 0x19 | 🟡 dans le profil | build |
| Vibreur | TCA9555 P0.3 | 🟡 commande prête, non utilisée | — |
| Boutons | BOOT GPIO61 = valider ; volume +/− (P1.0/P1.1) = haut/bas ; POWER P1.7 | 🟡 dans le profil | build |
| Wi-Fi | intégré à l'S31 | ✅ compile | build |
| Veille | alimentation coupée par l'expandeur (P1.3), veille profonde en repli | 🟡 compilée | — |
| USB haute vitesse (clé USB) | OTG HS UTMI, GPIO36 sélectionne le chemin | ⬜ désactivé | — |
| Audio | — | ➖ (lecteur de livres audio prévu plus tard) | — |

## EEGO Reader A4

Aucun changement de prise en charge. Le build `eego_a4` reste sur pioarduino 55.03.311. Les changements d'interface
du 4 Plus sont neutres pour lui : mêmes tailles de sections text/data/bss avant et après.
