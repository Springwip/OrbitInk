# Optimisation de la mémoire flash (EEGO A4 et Metalio 4 Plus)

Plan du mainteneur du 12/12/2026 (09:37Z) : libérer de la place dans la partition OTA avant de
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
| P1. Lexend Deca compressée en flash | 5 629 216 o | −103 024 o | 924 384 o | 129 360 o (+16) | 5 711 160 o (−102 992) |
| P2. Bitmaps Inter compressées | 5 539 616 o | −89 600 o | 1 013 984 o | 129 360 o (0) | 5 562 132 o (−149 028) |
| KOReader Sync réactivé | 5 560 816 o | +21 200 o | 992 784 o | 129 360 o (0) | 5 585 306 o (+23 174) |
| Fin de R3 : clavier, écrans de démarrage, portail bilingue, revue globale (cc7d1ef, pour mémoire) | 5 582 848 o | +22 032 o | 970 752 o | 129 376 o (+16) | 5 607 426 o (+22 120) |
| P9. Un seul moteur printf/scanf | 5 550 048 o | −32 800 o | 1 003 552 o | 129 376 o (0) | 5 580 538 o (−26 888) |
| P10. Langues d'interface SD retirées | 5 503 120 o | −46 928 o | 1 050 480 o | 126 392 o (−2 984) | 5 533 918 o (−46 620) |
| **Total depuis R3 Diagnostics** | **5 503 120 o** | **−750 432 o** | **1 050 480 o** | **−3 048 o** | **réserve 1 019 682 o** |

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

Décision du mainteneur du 12/12/2026 (08:58Z, précisée à 09:37Z) : retirer entièrement la prise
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

## P1 : Lexend Deca compressée en flash (sans perte)

Autorisée par le mainteneur le 12/12 (12:55Z). Lexend Deca reste intégrée au firmware : c'est
la police de lecture du mainteneur et la police de secours quand la carte SD manque.

### Ce qui change

- `scripts/build_scalable_font_assets.py` compresse chaque fichier TTF de Lexend
  (zlib niveau 9, flux brut) et vérifie à la compilation que la décompression redonne
  exactement les mêmes octets. Il génère aussi la taille et une empreinte FNV-1a.
- Au premier usage, `ScalableBuiltins.cpp` décompresse les quatre styles en PSRAM
  (mémoire interne seulement s'il n'y a pas de PSRAM), contrôle l'empreinte, puis ouvre
  la police directement depuis ce tampon, sans copie. En cas d'échec : message d'erreur
  dans le journal et repli sur le chemin habituel (aucune police affichée cassée).
- L'identifiant de cache des pages est calculé sur le TTF d'origine : les mises en page
  déjà construites restent valables.

### Une seule famille intégrée résidente

Demande du mainteneur (13:10Z) : pas de cohabitation inutile de familles en PSRAM.
`releaseUnusedScalableBuiltins()` libère la famille intégrée qui n'est plus choisie :

| Police de lecture choisie | PSRAM occupée par les polices intégrées |
| --- | --- |
| Lexend Deca | 238 220 o (Lexend seule) |
| Bitter (pack SD) | 421 280 o (Bitter seule) |
| Police personnelle de la carte SD | 0 (les deux sont libérées) |

Le test de fumée enchaîne 8 bascules Lexend ⇄ Bitter et vérifie à chaque tour qu'une
seule famille est prête, qu'aucune entrée Lexend périmée ne reste dans le moteur de rendu
et que la mémoire résidente revient exactement à la même valeur.

### Mesures

| Mesure | Avant (étape 5) | Après | Écart |
| --- | --- | --- | --- |
| Lexend Deca dans la flash | 238 220 o | 134 588 o | −103 632 o |
| firmware.bin A4 | 5 732 240 o | 5 629 216 o | −103 024 o |
| RAM statique A4 | 129 344 o | 129 360 o | +16 o |
| Metalio 4 Plus (app) | 5 814 152 o | 5 711 160 o | −102 992 o |
| PSRAM, Lexend choisie | 0 (lue dans la flash) | 238 220 o | +238 220 o |
| Décompression (simulateur) | – | 2 à 3 ms | à mesurer sur l'appareil |

## P2 : bitmaps des polices d'interface Inter compressées (sans perte)

### Ce qui change

- `scripts/build_ui_font_pack.py` compresse le tableau de bitmaps de chaque police
  d'interface Inter (5 tailles par appareil) dans `UiFontPack.generated.h` (fichier
  généré, ignoré par git), avec taille et empreinte FNV-1a.
- Les tables de glyphes, d'intervalles et de crénage restent en flash. La copie sans
  bitmap des descripteurs est calculée à la compilation : les bitmaps bruts ne sont
  plus liés dans le firmware.
- `inflateUiFonts()` s'exécute au démarrage, avant le premier affichage : un bloc PSRAM
  par police contient une copie de son descripteur suivie du bitmap décompressé, et la
  police pointe vers ce bloc. La RAM interne ne grossit pas. Une police impossible à
  décompresser emprunte une police valide, pour que les menus restent lisibles.
- Les glyphes sont identiques (compression sans perte, empreinte contrôlée) : aucun
  changement visuel, et les glyphes Inter actuels sont tous conservés.

### Mesures

| Mesure | Avant (P1) | Après | Écart |
| --- | --- | --- | --- |
| Bitmaps Inter A4 dans la flash | 167 656 o | 77 111 o | −90 545 o |
| Bitmaps Inter Metalio dans la flash | 239 946 o | 90 203 o | −149 743 o |
| firmware.bin A4 | 5 629 216 o | 5 539 616 o | −89 600 o |
| RAM statique A4 | 129 360 o | 129 360 o | 0 |
| Metalio 4 Plus (app) | 5 711 160 o | 5 562 132 o | −149 028 o |
| RAM statique Metalio | 134 324 o | 134 324 o | 0 |
| PSRAM A4 (permanente) | 0 | 167 656 o + 5 descripteurs | +≈168 Ko |
| PSRAM Metalio (permanente) | 0 | 239 946 o + 5 descripteurs | +≈240 Ko |
| Décompression au démarrage (simulateur A4) | – | 1 ms | à mesurer sur l'appareil |

### Tests

- Test de fumée du simulateur EEGO A4 : réussi (journal « UI fonts inflated: 168896
  bytes »). Chaque écran du test dessine du texte avec ces polices.
- Suite native : 2 629 tests sur 2 629 (voir `tests-natifs.md`).

### À valider sur l'appareil

1. Démarrage : le journal série affiche « UI fonts inflated » avec un temps de quelques
   millisecondes, et l'interface s'affiche normalement.
2. Lexend : ouvrir un livre ; le journal affiche « Lexend Deca inflated in … ms ».
3. Mémoire : relever dans Diagnostics la PSRAM libre et le plus grand bloc libre après le
   démarrage, après 10 changements de police Lexend ⇄ Bitter, 10 recherches dans le
   dictionnaire, 5 synchronisations BookOrbit et 10 ouvertures de livres ; les comparer
   à la version précédente. La PSRAM libre doit revenir au même niveau après chaque
   série (pas de fuite) et le plus grand bloc ne doit pas se réduire au fil des séries.

### Scénarios répétés sur simulateur (12/12/2026, fin de R3)

Demande du mainteneur (13:10Z) : vérifier que la compression des polices ne laisse ni fuite ni
coexistence inutile. Le simulateur n'a pas de PSRAM séparée (ses allocations passent par
le tas de l'hôte) : on y mesure donc **les fuites**, pas la fragmentation réelle de la
PSRAM, qui reste un contrôle sur appareil (point 3 ci-dessus).

Méthode : simulateur EEGO A4, carte de démonstration avec le pack Bitter, script
`/tmp/scripts/psram.sh` (session de travail) qui enchaîne K cycles de changement de police
Lexend ⇄ Bitter dans le menu de lecture, puis K × 5 recherches dans le dictionnaire, puis
K réouvertures du livre, et relève chaque seconde la mémoire tas en usage du processus
(`mallinfo2`, bibliothèque chargée par `LD_PRELOAD`, sans modifier le firmware). On compare
K = 1 et K = 6 au même état final (livre ouvert en Lexend), sur le firmware actuel et sur
celui d'avant P1/P2 (polices non compressées).

| Firmware | K = 1 | K = 6 | Écart (5 cycles de plus) |
| --- | --- | --- | --- |
| Actuel (P1 + P2, portail bilingue) | 63 907 216 o | 63 915 664 o | +8 448 o |
| Avant P1/P2 (Lexend et Bitter dans la flash) | 63 501 008 o | 63 509 536 o | +8 528 o |

- **Pas de fuite des polices** : 6 chargements de Bitter (421 280 o chacun) et 7
  décompressions de Lexend (238 220 o) laisseraient plusieurs mégaoctets s'ils fuyaient ;
  l'écart est de 8 Ko, identique à celui de l'ancien firmware (il ne vient donc pas des
  polices) et reste dans le bruit des mesures pendant le scénario (±200 Ko). Le journal
  confirme « Released the Bitter SD pack » à chaque retour à Lexend : une seule famille
  résidente.
- **Surcoût permanent** : +406 208 o par rapport à l'ancien firmware, soit Lexend
  décompressée (238 220 o) + polices d'interface décompressées (168 896 o) : exactement
  ce qui est attendu en PSRAM sur l'appareil, rien de plus.

## KOReader Sync réactivé (A4 et Metalio)

Autorisé par le mainteneur le 12/12 (12:55Z). Le commutateur `CROSSINK_APP_CAP_KOREADER_SYNC`
passe à 1 pour toutes les compilations (`platformio.ini`) : il avait été mis à 0 pour
faire tenir les liseuses Xteink, abandonnées depuis.

Ce qui revient : Réglages > Système > Sync Server (compte, adresse du serveur, mode
KOSync ou CrossPoint Sync), l'action rapide Sync Progress, les entrées de synchro du
lecteur, l'authentification au démarrage réseau. Les huit réglages du compte sont de
nouveau enregistrés ; un fichier de réglages qui les contient déjà les retrouve.
BookOrbit n'est pas touché : les deux synchros restent indépendantes.

| Mesure | Avant (P2) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 539 616 o | 5 560 816 o | +21 200 o |
| RAM statique A4 | 129 360 o | 129 360 o | 0 |
| Metalio 4 Plus (app) | 5 562 132 o | 5 585 306 o | +23 174 o |
| RAM statique Metalio | 134 324 o | 134 332 o | +8 o |

Réserve OTA : 992 784 o sur l'A4, 968 294 o sur la Metalio. L'objectif d'1 Mio
(1 048 576 o) sera atteint avec P9 (printf unique, ≈ −33 Ko) et P10 (chargement des
langues depuis la SD retiré, ≈ −47 Ko) sur les deux appareils.


## P9 : un seul moteur printf et un seul moteur scanf (A4 et Metalio)

Autorisé par le mainteneur le 12/12 (14:11Z), fait pendant l'audit. Étude :
`etudes-structurelles.md`, section 3.

### Ce qui change

newlib liait cinq moteurs de formatage, chacun tiré par une famille d'appelants. Le
fichier `src/platform/libc_single_format_engine.c` et quatre options `-Wl,--wrap` dans
`[base]` de `platformio.ini` redirigent trois d'entre eux vers les deux moteurs gardés :

| Moteur retiré | Remplacé par | Appelants |
| --- | --- | --- |
| `_svfiprintf_r` (chaînes, entiers) | `_svfprintf_r` (chaînes, flottants), déjà présent pour `snprintf` | `strftime` |
| `__ssvfscanf_r` (scanf avec flottants) | `__ssvfiscanf_r` (scanf entiers), déjà présent pour `tzset` | `sscanf` (licences LCP, catalogue, journal de synchro…) |
| `_vfprintf_r` et `vfprintf` (sortie FILE*) | `vsnprintf` dans un tampon de 128 o sur la pile (tampon exact sur le tas au-delà), puis `fwrite` | journaux IDF, `printf` de `heap_caps`, `fprintf` d'expat |

Pourquoi c'est sans effet visible :
- les deux moteurs `printf` viennent du même source newlib ; la variante « i » est la
  même compilée sans flottants, donc les formats entiers sortent à l'identique ;
- tous les `sscanf` de `src/`, `lib/` et du SDK n'utilisent que `%d %u %x %s %lld %lu %n`
  (relevé refait le 12/12 : `%2d`, `%4d`, `%2x`, `%7s`, `%31s`, `%47s`…), jamais de flottant ;
- un message plus long que 127 caractères est formaté dans un tampon exact puis libéré ;
  si cette allocation échoue, le message est abandonné, jamais tronqué.

Le simulateur n'utilise pas newlib : le fichier est exclu de `[simulator-base]`.

### Mesures

| Mesure | Avant (cc7d1ef) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 582 848 o | 5 550 048 o | −32 800 o |
| RAM statique A4 | 129 376 o | 129 376 o | 0 |
| Metalio 4 Plus (app) | 5 607 426 o | 5 580 538 o | −26 888 o |
| RAM statique Metalio | 134 356 o | 134 356 o | 0 |

Réserve OTA : 1 003 552 o sur l'A4, 973 062 o sur la Metalio.

La map de l'A4 confirme que `_svfiprintf_r` est écarté par l'éditeur de liens (adresse
0), que `__ssvfscanf_r` et `_vfprintf_r` ne sont plus liés, et que seuls `_svfprintf_r` et
`__ssvfiscanf_r` restent.

Pile : jusqu'à 128 o de plus le temps d'un `printf` (journaux IDF), sur la tâche qui écrit.

### À valider sur l'appareil

- Journaux série au démarrage et pendant la connexion Wi-Fi : messages complets, pas de
  ligne coupée, horodatages corrects.
- Export Diagnostics (Réglages > Diagnostics > Exporter) : rapport complet et lisible.
- Horloge de la barre d'état et dates des statistiques (`strftime`) inchangées.
- Ouverture d'un livre protégé LCP et synchro BookOrbit (lecture des dates par `sscanf`).

## P10 : langues d'interface lues depuis la carte SD retirées (A4 et Metalio)

Autorisé par le mainteneur le 12/12 (14:11Z) : l'anglais et le français restent intégrés ; césure,
dictionnaires et langues des livres inchangés. Étude : `etudes-structurelles.md`, section 4.

### Ce qui change

> Mise à jour du 13/12 : le moteur lui-même (`lib/LanguageCache`, le commutateur et
> ses tests) a été retiré du dépôt ; la description ci-dessous est l'état du 12/12.

Le commutateur `ORBITINK_SD_UI_LANGUAGES` (défaut 0, `lib/I18n/I18n.h`) retire du firmware
l'installateur de traductions YAML (`/.crossink/languages/`), sa table de clés
`TRANSLATION_KEYS` (35 760 o) et son index de recherche en RAM interne (2 984 o).

- **Langue** (Réglages > Système > Appareil) liste seulement English et Français ; un
  fichier YAML posé sur la carte est ignoré. La note sous la liste dit maintenant
  « Sélectionnez pour appliquer et redémarrer » (plus de chemin SD).
- Au démarrage, une langue installée par un firmware précédent (autre que EN ou FR)
  donne l'anglais. Le choix enregistré (`language`, `languageCacheGeneration`) et la copie
  installée (SPIFFS, ou `/.crosspoint/asset-cache.bin` en secours) ne sont pas effacés :
  un retour au firmware précédent les retrouve. Journal : « Interface language XX is not
  built in; using English ».
- `prepare()` et `validateSource()` refusent ; `supportedDownload()` répond non. Le
  téléchargement de langues était déjà coupé (`ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS = 0`) ;
  la compilation refuse désormais de l'activer sans les langues SD.
- Les deux emplacements de langue de 64 Kio de SPIFFS ne sont plus écrits. La table de
  partitions ne change pas ; la césure garde ses emplacements.
- Le code de l'installateur reste dans le dépôt : ses tests natifs le compilent avec la
  valeur 1. Il reste environ 2 Ko de l'analyseur, encore tiré par le service de
  téléchargement de ressources (branche « traduction » jamais atteinte).

### Mesures

| Mesure | Avant (P9) | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 5 550 048 o | 5 503 120 o | −46 928 o |
| RAM statique A4 | 129 376 o | 126 392 o | −2 984 o |
| Metalio 4 Plus (app) | 5 580 538 o | 5 533 918 o | −46 620 o |
| RAM statique Metalio | 134 356 o | 131 364 o | −2 992 o |

Réserve OTA : **1 050 480 o sur l'A4** (objectif d'1 Mio, 1 048 576 o, atteint) et
1 019 682 o sur la Metalio (il manque 28 894 o, que le lot TLS P7 du cycle suivant
devrait apporter).

La map de l'A4 confirme que `language_cache::install` et `language_cache::validate` ne
sont plus liés. `TRANSLATION_KEYS` l'était encore : `scripts/gen_i18n.py` ne le génère plus
depuis 057488c (A4 −32 472 o, Metalio −34 862 o).

### Tests

- Nouveau test natif `I18nBuiltinOnlyTest` (configuration du firmware), lancé trois fois :
  démarrage en anglais, en français, et avec une langue `DE` installée par un ancien
  firmware (donne l'anglais). Il vérifie que la liste ne propose que EN et FR même avec
  un YAML sur la carte, et que l'installation, la validation et le téléchargement refusent
  sans changer la langue.
- Les tests de l'installateur (`I18nIntegrationTest`, `LanguageBuiltinTest`,
  `date_formatting`) le compilent avec `ORBITINK_SD_UI_LANGUAGES=1` : ils sont inchangés.
- `scripts/test_sd_language_boot.py` vérifie maintenant qu'une langue installée par un
  ancien firmware démarre en anglais sans effacer le choix ni la copie installée. Ses cas
  « sélecteur » (installer, réappliquer, refuser un fichier SD) testaient la
  fonctionnalité retirée et ont été supprimés avec elle.

### À valider sur l'appareil

- Réglages > Système > Appareil > Langue : English et Français seulement ; passer de l'un
  à l'autre redémarre dans la bonne langue.
- Un fichier `/.crossink/languages/*.yaml` présent sur la carte n'apparaît pas et ne
  provoque pas d'erreur.
- Mise à jour depuis un firmware réglé sur une langue SD : démarrage en anglais ; retour
  au firmware précédent : la langue installée revient.
