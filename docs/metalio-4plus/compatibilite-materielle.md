# Compatibilité matérielle

Source des caractéristiques : projet du fabricant [CloudZao/Metalio-E-INK4-Plus](https://github.com/CloudZao/Metalio-E-INK4-Plus)
(licence MIT, ESP-IDF 6.1). OrbitInk n'a encore tourné sur aucun appareil réel : l'état ci-dessous est celui du logiciel.

La colonne « Vu sur un appareil » dit ce que le firmware d'origine (2.0.91) a montré sur un exemplaire. Elle ne vaut
pas pour tous : le fabricant monte des composants différents selon les séries (voir plus bas).

Légende : ✅ fait et vérifié en logiciel · 🟡 en cours ou provisoire · ⬜ pas commencé · ➖ hors périmètre.

| Composant | Détail | État | Vérifié par | Vu sur un appareil |
| --- | --- | --- | --- | --- |
| SoC ESP32-S31 | RISC-V 2×320 MHz, 512 Ko SRAM, PSRAM octale de 32 Mo à 200 MHz | ✅ compile et lie | build `metalio_eink4plus` | ESP32-S31 v0.0 |
| Chaîne de build | pioarduino 61.04.00, Arduino-ESP32 4.0, ESP-IDF 6.1, mbedTLS 4 | ✅ | build complet | — |
| Dalle 1216×684 (4,7", 297 ppi ; « E0470A14-AF » selon le fabricant) | bus parallèle 8 bits GPIO8–15, EPDiy | 🟡 pilote EPDiy du SDK FreeInk compilé et lié, 16 niveaux de gris, jamais essayé avec OrbitInk | build | oui, affichage correct |
| PMIC TPS65185 | derrière l'expandeur TCA9555, bus I²C partagé | 🟡 compilé (code du fabricant) | build | oui, détecté |
| Interface à 1216×684 | polices, marges, icônes, listes, menus | ✅ au simulateur | galerie (9 écrans) | — |
| Images de livres > 64 Ko de framebuffer | | ✅ corrigé (index 32 bits) | simulateur, comparaison avec un profil de référence | — |
| Tactile FT6336U | I²C 0x38, INT GPIO5, reset sur l'expandeur P1.2 | 🟡 dans le profil, axes à confirmer | build | oui, identifiant 0x64 |
| Carte microSD | SDMMC 4 bits à 20 MHz, CLK 24, CMD 25, D0–D3 20–23 | 🟡 dans le profil | build | oui, 4 bits à 20 MHz |
| Éclairage avant | froid GPIO6, chaud GPIO7, PWM 20 kHz | 🟡 dans le profil | build | — |
| Jauge batterie BQ27220 | I²C 0x55 | 🟡 dans le profil | build | oui, détectée |
| Horloge PCF8563 | I²C 0x51 | 🟡 dans le profil | build | oui, détectée |
| Accéléromètre SC7A20H | I²C 0x19 | 🟡 dans le profil | build | oui, 0x19 |
| Vibreur | TCA9555 P0.3 | 🟡 commande prête, non utilisée | — | — |
| Boutons | BOOT GPIO61 = valider ; volume +/− (P1.0/P1.1) = haut/bas ; POWER P1.7 | 🟡 dans le profil | build | touche d’alimentation |
| Wi-Fi | intégré à l'S31 | ✅ compile | build | oui |
| Veille | alimentation coupée par l'expandeur (P1.3), veille profonde en repli | 🟡 compilée | — | oui, veille légère du fabricant |
| USB haute vitesse (clé USB) | OTG HS UTMI, GPIO36 sélectionne le chemin | ⬜ désactivé | — | — |
| Audio | — | ➖ (lecteur de livres audio prévu plus tard) | — | — |

## Composants qui changent d'un exemplaire à l'autre

D'après les sources du fabricant, deux composants existent en deux versions. OrbitInk ne pilote que la première :

| Fonction | Pris en charge | Autre version | Sans prise en charge |
| --- | --- | --- | --- |
| Alimentation de l'écran | TPS65185 (0x68) | SY7636A (0x62) | l'écran reste éteint |
| Jauge de batterie | BQ27220 (0x55) | CX2271 (0x18) | niveau de batterie inconnu |

Le firmware ne sait pas lire la révision de la carte (1.2, 1.3 ou 1.4). Les écrans de contrôle du matériel
(`metalio_eink4plus-diag`) listent les composants qui répondent sur le bus I²C.

## EEGO Reader A4

Aucun changement de prise en charge. Le build `eego_a4` reste sur pioarduino 55.03.311. Les changements d'interface
du 4 Plus sont neutres pour lui : mêmes tailles de sections text/data/bss avant et après.
