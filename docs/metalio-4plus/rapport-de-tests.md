# Rapport de tests — bêta Metalio E-Ink 4 Plus

Date : 11 décembre 2026. Branche `beta`. **Aucun test n'a été fait sur un Metalio réel** : l'appareil n'est pas
encore livré. Tout ce qui suit est une validation logicielle.

## Compilation

| Build | Résultat | Détail |
| --- | --- | --- |
| `metalio_eink4plus` (ESP32-S31) | ✅ | application 6 049 326 octets sur 6 553 600 (92,3 %), environ 492 Ko de marge |
| `eego_a4` | ✅ | text 4 164 009 / data 1 880 490 / bss 10 195 363 octets, identiques avant et après l'adaptation de l'interface |
| `metalio-4plus-simulator` | ✅ | binaire natif Linux |
| `eego-a4-simulator` | ✅ | profil de référence pour comparer les rendus (remplace `x4-pro-simulator`, retiré de main le 11 décembre 2026) |
| `metalio_eink4plus` avec profil 4 Plus et pilote EPDiy | ✅ | application 6 076 106 octets (92,7 %) ; les symboles du pilote EPDiy sont présents dans l'ELF et le pilote SSD1677 provisoire n'y est plus |
| Patchs SDK `0001` + `0002` | ✅ | s'appliquent dans l'ordre sur une copie propre du SDK épinglé (19a5bcc) |
| `eego_a4` après le profil 4 Plus | ✅ | text/data/bss toujours 4 164 009 / 1 880 490 / 10 195 363 octets |
| GitHub Actions « Beta build » | ✅ (run du commit 4b723f6) | les deux firmwares et la galerie à chaque push sur `beta` |

## Interface au simulateur (1216×684, vrai moteur de rendu)

Depuis la synchronisation avec main du 11 décembre 2026, `metalio-4plus-simulator` repose sur le profil
simulateur EEGO A4 (tactile avec touche Accueil, éclairage chaud/froid, horloge, jauge) au lieu du profil X4 Pro,
supprimé de main. La galerie complète a été régénérée sur ce profil : 9 écrans sur 9.

Galerie de 9 écrans produite par `scripts/simulator_gallery.py` : accueil Lyra (sans livre et avec livre), accueil
BookOrbit, explorateur de fichiers, bibliothèque, menu Transferts, Réglages, première page de lecture, page suivante.

- ✅ Les textes, marges, lignes de liste, en-têtes, onglets et icônes de l'accueil BookOrbit sont proportionnés à
  297 ppi. Vérification visuelle de chaque capture.
- ✅ Les images de livres s'affichent correctement. Avant correctif, elles étaient corrompues au-delà de 64 Ko de
  framebuffer ; le rendu de la même page sur le profil X4 Pro (retiré depuis) a servi de référence.
- ✅ Écrans connectés à BookOrbit capturés (11 décembre 2026) par `scripts/metalio_readme_gallery.py`, contre un
  serveur BookOrbit jetable (Docker) : accueil BookOrbit synchronisé, bibliothèque, statistiques, lecture,
  dictionnaire, catalogue distant, personnalisation de l'accueil, réglages. 8 écrans sur 8, avec l'interface
  d'avant R3. Ces captures et leur script sont conservés par le tag `archive/beta` (commit b22ec18 de la 0.1.0-beta.1)
  (`docs/images/metalio-4plus/`, `scripts/metalio_readme_gallery.py`).

## Test de fumée du simulateur (`scripts/run_simulator_smoke_test.py`)

| Profil | Résultat |
| --- | --- |
| `metalio-4plus-simulator` | ✅ réussi en entier (11 décembre 2026, après le commit 28defb8) |
| `eego-a4-simulator` | ✅ réussi en entier |

Le test s'arrêtait auparavant dans le menu du lecteur (« Reader restored by simulated Home key tap at drawer
root ») sur tous les profils. C'était un défaut du test : il envoyait deux appuis sur la touche Accueil à environ
240 ms d'intervalle, ce que le firmware lit à juste titre comme un double appui (fenêtre de 300 ms). Le test attend
maintenant la fin de cette fenêtre. Le test faisait aussi une hypothèse de géométrie : il touchait le bouton tactile
du panneau d'éclairage à mi-hauteur d'écran. Il vise maintenant la position publiée par le panneau.

## Tests natifs (CTest, `test/`)

2 596 tests sur 2 620 passent. Les 24 restants (14 échecs, 10 non compilés) viennent tous de l'environnement de test
local (GCC 13, plus strict que la chaîne habituelle). Ils portent sur des fichiers que la branche bêta ne modifie
pas :

- en-têtes manquants (`snprintf`, `powf`, `uint32_t`) ;
- avertissements traités comme erreurs (`-Werror`) ;
- scripts qui cherchent un passage précis dans un fichier source.

## Non vérifiable sans l'appareil

Affichage réel (pilote EPDiy, formes d'onde, rafraîchissements), tactile, boutons, carte SD, éclairage, batterie,
veille et consommation, Wi-Fi réel, mémoire disponible en fonctionnement. Voir les
[contrôles à réception](controles-a-reception.md).
