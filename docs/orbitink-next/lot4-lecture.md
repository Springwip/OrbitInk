# Lot 4 — Reading Experience

Branche `develop/orbitink-next`. Statuts : Planifié, En développement, Implémenté, Tests
automatiques, Simulateur, Appareil, Dans main, Publié.

## 4a — Tome suivant de la série en fin de livre

Statut : Implémenté · Simulateur. Appareil : à valider.

L'écran de fin de livre proposait déjà les livres suivants du même dossier (ordre des
noms de fichiers). Il propose désormais en premier **Suite de la série : <titre>**, le
tome suivant de la même série présent sur la carte, quel que soit son dossier.

Source : l'index de la Bibliothèque (`/.crosspoint/library.idx`), qui garde pour chaque
livre la série et la position lues dans les métadonnées EPUB (`calibre:series` /
`calibre:series_index`, ou `belongs-to-collection` / `group-position` en EPUB 3) quand
l'option « métadonnées » de la Bibliothèque est active (par défaut). Le tome retenu est
celui de même nom de série dont la position est la plus petite après celle du livre
terminé. L'index est lu tel que la Bibliothèque l'a laissé, même s'il doit être
rafraîchi ; le chemin trouvé est vérifié sur la carte avant d'être proposé. Sans série,
sans index ou sans tome suivant sur la carte, l'écran reste celui d'avant.

Code : `NextBookFinder::findNextInSeries()` (deux passes sur les enregistrements de
l'index, rien de gardé), `EndOfBookOptions` (les suggestions sont maintenant des chemins
complets). Une chaîne : `STR_NEXT_IN_SERIES_FORMAT` (anglais, français).

Mesures : image EEGO A4 6 064 000 o (+1 232 o par rapport au lot 3a), RAM statique +8 o.
Temps : deux lectures de l'index à la fin du livre, sur la tâche de rendu, comme la
recherche existante dans le dossier.

Tests : simulateur EEGO A4 avec trois EPUB d'une même série (tomes 1 et 3 dans un
dossier, tome 2 dans un autre) : fin du tome 1 → « Suite de la série : La Saga, tome 2 »
puis « Tome 3 » (dossier) ; Valider ouvre le tome 2 ; fin du tome 3 → écran de fin
simple. Capture : `docs/orbitink-next/images/sim-a4-next-in-series.png`.

À valider sur l'appareil : une vraie série téléchargée depuis BookOrbit (le serveur écrit
les métadonnées de série dans l'EPUB ?), durée avec une bibliothèque de plusieurs
centaines de livres.

Limites : seulement les tomes déjà sur la carte ; un tome absent n'est pas encore
proposé au téléchargement depuis BookOrbit (piste : lien vers la série dans le catalogue,
le détail du livre BookOrbit donnant `seriesId` et `seriesIndex`).

## 4b — Minuteur de veille

Statut : Implémenté · Tests automatiques (catalogue du menu) · Simulateur. Appareil : à
valider.

Menu du lecteur EPUB, onglet « … » : **Minuteur de veille**, choix Désactivé, 15, 30,
45, 60 ou 90 min, ou **Fin du chapitre**. La ligne affiche le temps restant
(« encore 24 min »). À l'échéance, ou en tournant la dernière page d'un chapitre, la
liseuse se met en veille comme après le délai d'inactivité : position enregistrée, écran
de veille, synchro à la veille si elle est activée. Le minuteur vit en RAM seulement :
une mise en veille ou un redémarrage l'éteint ; un téléchargement ou une synchro en
cours passe d'abord (le minuteur attend la fin, comme la veille automatique).

Code : `src/util/SleepTimer.{h,cpp}` (état atomique, aucun stockage), vérification dans
la boucle principale juste avant celle de la veille automatique, signal de fin de
chapitre au passage d'une section à la suivante dans `EpubReaderActivity`, ligne du menu
dans `EpubReaderDrawerActivity`. Le test natif du catalogue du menu
(`test/reader_drawer_model`) est mis à jour pour la nouvelle ligne.

Mesures : image EEGO A4 6 065 296 o (+1 296 o par rapport au lot 4a), RAM statique +16 o.

Tests : simulateur EEGO A4 : choix « Fin du chapitre », fermeture du menu, page suivante
depuis la couverture → « Sleep timer fired », sortie du lecteur, écran de veille.
Capture : `docs/orbitink-next/images/sim-a4-sleep-timer.png`.

À valider sur l'appareil : un minuteur de 15 min ; la reprise au début du chapitre
suivant au réveil ; aucun déclenchement pendant une synchro.

Limites : « Fin du chapitre » suit les sections de l'EPUB (un fichier de l'EPUB peut
regrouper ou couper des chapitres) ; lecteurs XTC et TXT : minutes seulement (le menu
n'existe que dans le lecteur EPUB).

## 4c — Design system : accueil compact (premier prototype)

Référence : branche `design/orbitink-interface` (7a00323), documents copiés dans
[`docs/design-system.md`](../design-system.md) et [`docs/interface-concept/`](../interface-concept/README.md)
(maquettes SVG : documentation seulement, rien dans le firmware). Analyse de faisabilité
validée avant implémentation.

Ce qui change, uniquement dans le thème BookOrbit :

- **Chiffres** : sous-ensemble Inter Bold limité à 21 glyphes (chiffres, `% + , - . / : < h m`,
  espace), 20 pt sur A4 et 28 pt sur Metalio (`lib/EpdFont/builtinFonts/figures_*_bold.h`,
  `FIGURES_FONT_ID`). `figures_charset::fits()` bascule sur la police d'interface dès qu'une
  valeur contient un autre caractère (dates « 14 déc. », mots). IBM Plex Mono est écarté :
  deuxième famille pour quelques chiffres, au même coût. Licence OFL d'Inter ajoutée à
  `lib/EpdFont/builtinFonts/source/Inter/OFL.txt`.
- **Tuiles** : un filet en tête de tuile (1 px A4, 2 px Metalio) au lieu d'un cadre arrondi.
  Un seul point de dessin (`BookOrbitHomeTiles::drawTileFrame`). L'anneau de sélection ne
  change pas.
- **Livre en cours** : carte claire au lieu de noire ; « En cours », titre sur deux lignes,
  auteur, chapitre, puis barre de progression, pourcentage et temps restant. Les espacements
  passent par `ORBITINK_UI_PX` : sur Metalio, le titre ne chevauche plus la ligne « En cours ».
- **Semaine (2×1)** : total en grands chiffres, histogramme des sept jours à côté.
- **Mise en page « Essentiel »** (`Layout::Essentials`), nouvelle page d'accueil par défaut :
  livre en cours, semaine et série côte à côte, objectif annuel, autres livres en cours,
  état de la synchro BookOrbit en pied. L'ancienne grille reste disponible (mise en page
  « Accueil ») ; une page personnalisée n'est pas modifiée. Le portail web liste la nouvelle
  mise en page automatiquement.

Mesures (environnement de build, pas l'appareil) :

| | EEGO A4 |
| --- | --- |
| Image firmware après fusion de `beta` (cb83c23) | 6 083 584 o |
| Après 4c | 6 086 096 o (+2 512 o) |
| RAM statique | +40 o (objets `EpdFont`/`EpdFontFamily` des chiffres) |
| RAM dynamique, tampons | aucun ajout : polices en flash, pas de nouveau tampon d'image |

Performance : non mesurée sur appareil. Le dessin fait moins de pixels noirs (plus de carte
pleine) et le même nombre d'appels de texte ; la police des chiffres est une police intégrée
non compressée, sans décompression au rendu.

Tests : `FiguresFontTest` (5 tests : couverture exacte du jeu de caractères aux deux tailles,
rien de plus, chiffres plus grands que l'ancienne police, valeurs acceptées et refusées) ;
`BookOrbitHomePagesTest` mis à jour (23/23 : la nouvelle mise en page pave la grille, page
par défaut). `test_i18n` OK (`STR_HOME_LAYOUT_ESSENTIALS` en anglais et français).

Galerie simulateur (avant à gauche, après en anglais puis en français) :

![Accueil A4 avant/après](images/sim-a4-home-before-after.png)

![Accueil Metalio avant/après](images/sim-metalio-home-before-after.png)

*Captures du simulateur (`eego-a4-simulator`, 552×768, et `metalio-4plus-simulator`,
680×1212), carte SD de test sans historique de lecture : les compteurs sont à zéro.*

À vérifier sur l'A4 :

1. Accueil BookOrbit (thème BookOrbit) : filets lisibles à 1 px, pas de rémanence de
   l'ancienne carte noire après un rafraîchissement complet.
2. Grands chiffres nets (série, semaine, terminés) ; une valeur avec lettres (date de fin
   prévue) en police d'interface.
3. Navigation aux boutons : l'anneau de sélection entoure bien chaque tuile ; Confirmer
   sur le livre en cours rouvre le livre.
4. Une page d'accueil déjà personnalisée garde sa mise en page.
5. Temps d'affichage de l'accueil comparable à avant (journal PERF de `eego_a4-debug`).

Limites : premier écran seulement ; bibliothèque, catalogue, statistiques, menu du
lecteur, dictionnaire, réglages, diagnostics et portail suivront, chacun comparé à sa
maquette. Barre de navigation à quatre destinations non implémentée (option à évaluer).

## Suite du lot

| Fonction | Statut | Remarque |
| --- | --- | --- |
| Progression et annulation de l'indexation du dictionnaire, indexation à l'installation | Planifié | sur le code corrigé de `main` (PR #5), après la fusion de `beta` dans cette branche ; comportement validé du dictionnaire inchangé |
| Bilan de session | Planifié | `ReadingSessionStats` calcule déjà les données |
| Profils de lecture nommés | Planifié | surcharges par livre existantes |
