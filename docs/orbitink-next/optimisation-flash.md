# Optimisation de la mémoire flash (EEGO A4 et Metalio 4 Plus)

Plan de Joel du 12/12/2026 (09:37Z) : libérer de la place dans la partition OTA avant de
terminer R3, étape par étape, chaque étape mesurée et livrée dans un commit séparé.
Plancher : au moins 300 000 o de réserve dans l'emplacement OTA de 6 553 600 o.

Toutes les tailles viennent de vraies compilations (`pio run -e eego_a4`, fichier
`firmware.bin` ; `pio run -e metalio_eink4plus`, ligne « Flash: » de PlatformIO). Les temps
viennent du simulateur : ils devront être confirmés sur l'appareil.

## Récapitulatif

| Étape | A4 firmware.bin | Gain net | Réserve OTA A4 | RAM statique A4 | Metalio (app) |
| --- | --- | --- | --- | --- | --- |
| Avant (R3 Diagnostics, b2c6686) | 6 253 552 o | – | 300 048 o | 129 440 o | – |
| XTC désactivé sur les appareils (`ORBITINK_APP_CAP_XTC=0`) | 6 194 976 o | −58 576 o | 358 624 o | – | – |
| Écran R3 Mises à jour (a157348, pour mémoire) | 6 199 472 o | +4 496 o | 354 128 o | 129 480 o | 6 279 768 o |
| 1. Bitter sur la carte SD | 5 779 760 o | −419 712 o | 773 840 o | 129 488 o (+8) | 5 860 154 o (−419 614) |
| XTC supprimé complètement | 5 778 400 o | −1 360 o | 775 200 o | 129 480 o (−8) | 5 858 836 o (−1 318) |
| 4. Cinq thèmes hérités supprimés | 5 731 680 o | −46 720 o | 821 920 o | 129 344 o (−136) | – |
| 5. OrbitInk par défaut et migration | 5 732 240 o | +560 o | 821 360 o | 129 344 o (0) | 5 814 152 o (−44 684 pour 4 et 5) |
| **Total depuis R3 Diagnostics** | **5 732 240 o** | **−521 312 o** | **821 360 o** | **−96 o** | – |

## Étape 1 : Bitter sur la carte SD

### Ce qui change

- Les quatre fichiers Bitter (régulier, gras, italique, gras italique : 421 280 o de
  contours TrueType) ne sont plus intégrés au firmware. Lexend Deca reste intégrée.
- Le firmware les lit dans un pack de ressources sur la carte : `/fonts/Bitter/`
  (ou `/.fonts/Bitter/`), fichiers `Bitter-Regular.ttf`, `Bitter-Bold.ttf`,
  `Bitter-Italic.ttf`, `Bitter-BoldItalic.ttf`, avec `OFL.txt` (licence SIL OFL 1.1) et
  `README.txt`.
- `scripts/build_bitter_pack.py <dossier> [--zip]` fabrique le pack à partir des sources
  du dépôt (`lib/EpdFont/scalableFonts/bitter_*.ttf`) et vérifie la somme de contrôle de
  chaque police. Le zip fait 215 804 o.
- Aucun téléchargement, aucun accès réseau : le pack se copie comme n'importe quel fichier
  (USB, portail web, WebDAV).

### Comportement

- **Choix conservé.** Le réglage « Bitter » de l'utilisateur n'est jamais modifié.
- **Pack absent, incomplet, illisible ou corrompu** (fichier manquant, tronqué, somme de
  contrôle fausse, glyphe « T » impossible à dessiner) : les livres s'affichent en Lexend
  Deca, sans erreur ni redémarrage. La liste des polices affiche « Bitter (SD pack
  missing) » / « Bitter (pack SD absent) ». Quand le pack revient, Bitter revient.
- **Sans carte SD** : même repli sur Lexend Deca ; pas de plantage.
- **Famille SD nommée Bitter** : la liste des polices personnalisées ne la montre plus ; un
  ancien choix de cette famille devient le choix intégré « Bitter » (une seule sauvegarde
  des réglages).
- **Fichiers ouverts** : chaque police est chargée en PSRAM puis le fichier est fermé.
  Rien ne reste ouvert sur la carte (mode USB, envois web).

### Mesures

| Mesure | Avant | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 6 199 472 o | 5 779 760 o | −419 712 o (brut : 421 280 o de polices) |
| Réserve OTA A4 | 354 128 o | 773 840 o | +419 712 o |
| RAM statique A4 | 129 480 o | 129 488 o | +8 o |
| Metalio 4 Plus (app) | 6 279 768 o | 5 860 154 o | −419 614 o |
| RAM statique Metalio | 134 452 o | 134 460 o | +8 o |
| PSRAM, Bitter choisi | 0 (lu dans la flash) | 421 280 o résidents | +421 280 o |
| PSRAM, autre police | 0 | 0 | 0 |
| Chargement du pack (simulateur) | – | 6 ms | à mesurer sur l'appareil |

- **PSRAM.** Les polices intégrées étaient lues directement dans la flash. Les polices du
  pack sont copiées en PSRAM (8 Mo sur l'A4) seulement quand Bitter est choisi, et
  libérées quand le pack change. Le cache de glyphes (2 Mo) ne change pas.
- **Temps de rendu.** Les glyphes sont rastérisés depuis la PSRAM au lieu de la flash
  projetée en mémoire : le coût attendu est équivalent. À mesurer sur l'appareil
  (ouverture d'un livre en Bitter, première page, tourne-page).
- **Batterie.** Une lecture unique de 421 Ko sur la carte au premier usage de Bitter
  après le démarrage ou un changement de pack. Ensuite, aucun accès à la carte.
- **Caches de mise en page.** L'identité des polices Bitter dépend maintenant du contenu
  du pack. Les livres en Bitter refont donc leur mise en page une fois. Les identités de
  Lexend Deca ne changent pas : leurs caches restent valides.
- **Retour à la version précédente.** L'ancienne version contient Bitter et lit le même
  réglage : elle affiche Bitter normalement (avec une nouvelle mise en page). Le pack
  reste sur la carte sans gêner.

### Tests

- Test de fumée du simulateur (`scripts/run_simulator_smoke_test.py`, qui installe le
  pack dans la carte simulée) : réussi. Le nouveau contrôle `verifyBitterSdPack` vérifie :
  - le chargement, l'identité 12 pt distincte de Lexend, la détection du pack ;
  - que le registre des polices SD ne montre pas Bitter ;
  - le repli sur Lexend Deca sans pack, avec un pack incomplet, un fichier tronqué et un
    fichier corrompu, sans changer le réglage enregistré ;
  - le retour du pack avec la même identité ;
  - la conversion d'une famille SD « Bitter » en choix intégré, avec une seule sauvegarde.
- Compilations A4 et Metalio réussies.

### À valider sur l'appareil

1. Copier le pack dans `/fonts/Bitter/`, choisir Bitter, ouvrir un livre : la police doit
   être Bitter ; le journal série montre `Bitter loaded from the SD pack in … ms`.
2. Retirer le pack (ou la carte) : Lexend Deca s'affiche, le réglage reste « Bitter (pack
   SD absent) », aucun redémarrage.
3. Remettre le pack : Bitter revient.
4. Mesurer le temps d'ouverture d'un livre et de la première page en Bitter, avant et après.

## Suppression complète du format XTC

Décision de Joel du 12/12/2026 (08:58Z, précisée à 09:37Z) : retirer entièrement la prise
en charge des livres XTC (`.xtc`, `.xtch`) sur les deux appareils. La première étape
(08:58Z) désactivait seulement le format dans les compilations des appareils
(`ORBITINK_APP_CAP_XTC=0`, −58 576 o). Celle-ci supprime le code lui-même.

### Ce qui disparaît

- Le lecteur XTC (`XtcReaderActivity`, son menu, sa table des chapitres, sa navigation) et
  la bibliothèque `lib/Xtc` (analyseur, types).
- Le réglage de barre d'état propre à XTC et l'option « Haut et bas » qui n'existait que
  pour lui, la case « XTC » des filtres de la bibliothèque, les chemins XTC de l'accueil,
  des couvertures de veille, de la synchronisation des statistiques, de la synchronisation
  USB, du transfert Nearby et du portail web.
- Les tests qui ne portaient que sur XTC (analyseur, navigation, remplacement d'un livre
  XTC). Les autres tests ont été adaptés, aucun n'a été assoupli.

### Fichiers XTC encore présents sur la carte

- **Jamais supprimés.** Le firmware ne touche pas à ces fichiers.
- **Ignorés sans erreur** : l'index de la bibliothèque ne les compte pas comme des livres
  (test natif `LibraryBuilderTest.FileTypesKeepMarkdownSeparateAndIgnoreLeftoverXtc`), le
  navigateur de fichiers ne les affiche pas, la synchronisation ne les envoie pas.
- **Récents** : une entrée XTC est retirée de la liste des livres récents au chargement.

### Données enregistrées et retour à la version précédente

- Les valeurs enregistrées des réglages XTC (`xtcStatusBarMode`, `libraryShowXtc`,
  `legacyXtcTopUsesBottom`) restent lues et réécrites telles quelles : la version
  précédente les retrouve.
- Le préfixe de cache `xtc_` reste reconnu par Fichiers et cache, et le bit 2 des types de
  fichiers de la bibliothèque reste réservé.
- Après un retour à la version précédente, les livres XTC réapparaissent (index
  reconstruit) ; seule leur place dans les récents est perdue.

### Mesures

| Mesure | Avant (Bitter sur SD) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 779 760 o | 5 778 400 o | −1 360 o |
| Réserve OTA A4 | 773 840 o | 775 200 o | +1 360 o |
| RAM statique A4 | 129 488 o | 129 480 o | −8 o |
| Metalio 4 Plus (app) | 5 860 154 o | 5 858 836 o | −1 318 o |
| RAM statique Metalio | 134 460 o | 134 428 o | −32 o |
| PSRAM | – | – | 0 |

Le gain brut du format XTC est de 59 936 o sur l'A4 (58 576 o à l'étape de désactivation,
1 360 o ici) : l'essentiel du code était déjà écarté par la désactivation. Cette étape
retire surtout du code source (environ 5 500 lignes) et des tests, ce qui simplifie la
maintenance. Aucun effet sur le temps de rendu : aucun chemin de lecture EPUB n'a changé.

### Tests

- Compilations A4 et Metalio réussies.
- Tests natifs : aucun nouvel échec par rapport à `develop/orbitink-next` avant la
  suppression (les échecs restants existaient déjà, voir l'audit).
- Test de fumée du simulateur (`scripts/run_simulator_smoke_test.py`, EEGO A4) : réussi.

### À valider sur l'appareil

1. Laisser un fichier `.xtc` sur la carte, démarrer : aucune erreur, le fichier n'apparaît
   ni dans la bibliothèque ni dans le navigateur de fichiers.
2. Synchroniser avec BookOrbit : aucune entrée XTC envoyée.

## Étape 4 : suppression de cinq thèmes hérités

### Ce qui disparaît

- Les thèmes Lyra 3 Covers (« Lyra Extended »), Lyra Carousel, Cover Grid, RoundedRaff et
  Dashboard, leurs fichiers (`Lyra3CoversTheme`, `LyraCarouselTheme`, `RoundedRaffTheme`,
  `CoverGridHomeUi`) et leurs chaînes EN/FR.
- Dans l'accueil : le cache d'images du carrousel (un écran complet par livre récent), la
  grille de couvertures et les chemins propres au Dashboard.
- Les branches propres à ces thèmes dans les réglages (onglets RoundedRaff, en-têtes de
  section), le remappage des boutons, le portail web et les tests qui ne portaient que sur
  eux (bords de la grille de couvertures, cache du carrousel). Les autres tests tournent
  maintenant sur Classic, Lyra, Minimal ou BookOrbit ; aucun n'a été assoupli.

### Ce qui reste

- Classic, Lyra et Minimal (le thème OrbitInk/BookOrbit en dérive) et la grille de la
  bibliothèque OrbitInk.
- L'écran de veille **Dashboard** : ce n'est pas un thème. `DashboardTheme` ne garde que
  son dessin de veille.
- Les valeurs enregistrées 2, 3, 4, 6 et 7 sont réservées et ne seront jamais réutilisées :
  une version antérieure les lirait comme les anciens thèmes.

### Mesures

| Mesure | Avant (XTC supprimé) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 778 400 o | 5 731 680 o | −46 720 o |
| Réserve OTA A4 | 775 200 o | 821 920 o | +46 720 o |
| RAM statique A4 | 129 480 o | 129 344 o | −136 o |
| PSRAM | – | – | 0 |

L'étude du 12/12 estimait −21 616 o pour les seuls fichiers de thèmes. Le gain réel est
plus du double, car le code de l'accueil qui ne servait qu'au carrousel et à la grille de
couvertures (cache disque, vignettes, saisie) part aussi. Aucun effet sur le temps de rendu
des thèmes conservés : leurs chemins de dessin n'ont pas changé.

## Étape 5 : OrbitInk par défaut et migration des thèmes supprimés

### Comportement

- **Nouvelle installation** : le thème par défaut est OrbitInk (BookOrbit) au lieu de Lyra.
- **Appareil qui utilisait un thème supprimé** : au démarrage suivant, le réglage passe à
  OrbitInk (jamais au thème par défaut d'une autre version), tous les autres réglages sont
  gardés, et le fichier de réglages est réécrit une fois. Cela vaut pour le fichier JSON
  actuel comme pour l'ancien format binaire.
- **Caches du carrousel** : les instantanés `/.crosspoint/home_carousel_cache_*.bin` (et
  `.tmp`) sont supprimés une seule fois, au moment de la migration. Ils ne servent plus.
- **Thèmes conservés** : Classic, Lyra et Minimal restent tels quels, aucun changement.
- **Repli si OrbitInk ne peut pas démarrer** : si l'accueil OrbitInk ne peut pas être alloué
  en mémoire, l'accueil s'affiche avec la mise en page Minimal (journal
  `Cannot allocate BookOrbit Home; using Minimal`), sans plantage. Une valeur de thème
  inconnue s'affiche aussi en Minimal.
- **Retour à la version précédente** : elle lit la valeur 8 comme BookOrbit, qu'elle
  connaît. L'appareil reste donc en OrbitInk, avec les mêmes réglages. Un carrousel
  éventuellement réactivé là-bas recrée ses images à la demande.

### Mesures

| Mesure | Avant (étape 4) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 731 680 o | 5 732 240 o | +560 o |
| Réserve OTA A4 | 821 920 o | 821 360 o | −560 o |
| RAM statique A4 | 129 344 o | 129 344 o | 0 |
| Metalio 4 Plus (app), étapes 4 et 5 | 5 858 836 o | 5 814 152 o | −44 684 o |
| RAM statique Metalio, étapes 4 et 5 | 134 428 o | 134 308 o | −120 o |

### Tests

- Test de fumée du simulateur (EEGO A4) : réussi. Nouveau contrôle au démarrage :
  - premier démarrage sans réglages : le thème est OrbitInk ;
  - chaque valeur 0 à 8 relue depuis le JSON : 2, 3, 4, 6 et 7 deviennent OrbitInk, les
    autres sont gardées ;
  - chargement complet d'un fichier de réglages avec Lyra Carousel (valeur 4) et trois
    caches de carrousel : le thème devient OrbitInk, les caches sont supprimés et la valeur
    migrée est bien réécrite dans le fichier.
- Le harnais des tests d'intégration fixe explicitement Lyra, pour lequel ses scénarios ont
  été écrits.

### À valider sur l'appareil

1. Installer par-dessus une version réglée sur Lyra Carousel ou Dashboard : l'accueil
   s'ouvre en OrbitInk, les autres réglages sont intacts, les fichiers
   `home_carousel_cache_*.bin` ont disparu de `/.crosspoint/`.
2. Revenir à la version précédente : l'accueil reste en OrbitInk.
3. Choisir l'écran de veille Dashboard : il s'affiche comme avant.
