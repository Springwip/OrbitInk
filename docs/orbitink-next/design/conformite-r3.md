# Conformité R3 — suivi par écran

Référence : branche `design/orbitink-interface` @ `e08d8d7` (R3, lecture seule). Méthode :
chaque écran est placé d'après les JSON de géométrie (`technical-layouts/<appareil>/<langue>/`),
arrondis par bords (`x = round(x × s)`, `s = 684/552` sur la Metalio). Captures : simulateur
uniquement (`eego-a4-simulator` 552 × 768, `metalio-4plus-simulator` 684 × 1216), jamais une
validation matérielle.

## Fondations (communes à tous les écrans)

| Élément R3 | Mise en œuvre | Écart |
|---|---|---|
| Polices Inter / Inter Bold | `display_19_bold` / `display_24_bold` (titres et grands nombres, 40 px R3 → 39,6 px A4, 50 px Metalio), `title_14_bold` / `title_18_bold` (titres de livres et valeurs 27–30 px R3), UI existante pour le reste | Graisse 600 rendue en Bold (deux graisses seulement) |
| Icônes (74, viewBox 24, trait 1,7) | `assets/orbitink-icons` → en-têtes 1 bit : 26/32 px, petites 20/25 px, états vides 48/60 px | Aucun moteur SVG embarqué (conforme) |
| Batterie 3 segments | `OrbitInkUi::drawBattery()` dessinée au pixel (contour, borne, 3 emplacements), seuils 0 / 1–33 / 34–66 / 67–100, inconnu = tiret | Dessinée plutôt que rastérisée : le rendu 1 bit du SVG donnait un contour irrégulier à 26 px |
| Pourcentage exact | Texte aligné à droite dans la boîte R3 (430, 6, 58 × 32) | Sur la Metalio la boîte s'étend vers la gauche jusqu'au Wi-Fi (police plus large) |
| Recharge | Glyphe séparé à (376, 12), affiché quand l'USB est branché | État « chargeur réel » à valider sur appareil (USB branché ≠ en charge) |
| Wi-Fi | `wifi` connecté, `wifi_off` sinon | — |
| Gris R3 | Texte gris → noir ; filets et contours #B8B8B8 → noir 2 px ; surfaces grises → tramage | Règle R3 « monochrome en production » |
| Navigation | Accueil / Bibliothèque / BookOrbit / Réglages, cellules 126 × 80, marqueur 40 × 3, icônes 26 à y 701, libellés 19 px | — |

## Écrans

| # | Écran | État | Commit |
|---|---|---|---|
| 01 | Accueil (normal, vide, hors ligne, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 577208e |
| 02 | Bibliothèque (grille, liste, filtres, vide, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | (ce lot) |
| 03–14 | Autres écrans | À faire, ordre de la matrice des écarts | — |

### 01 — Accueil

Captures : `docs/orbitink-next/images/r3/01-home-*.png` (maquette R3 / avant / après).

Écarts justifiés :

1. **Points de page** au-dessus de la barre de navigation : R3 montre une seule page ;
   les pages personnalisées BookOrbit sont conservées (exigence « préserver les widgets et
   pages »), les points l'indiquent.
2. **Ordre de focus** : carte de reprise, puis action de synchronisation (R3 : synchro en
   premier). Confirmer sur un Accueil neuf reprend toujours le livre, comme avant.
3. **Hors ligne** : affiché dès que le Wi-Fi n'est pas connecté, ce qui est l'état habituel
   d'une liseuse entre deux synchros. La ligne indique alors « Hors ligne · synchro 13:58 ».
4. **Sans objectif annuel** : la carte compte les livres terminés sur cette liseuse, sans
   pourcentage ni barre (R3 : « objectif non configuré jamais inventé »).
5. **Accueil vide** : ni objectif ni ligne de synchro, comme la maquette.
6. **Autres lectures** : Metalio uniquement (deux lignes, place prévue par R3) ; l'A4 n'en
   a pas la place, comme la maquette. Les livres restent accessibles par la Bibliothèque.
7. **Metalio, tailles de texte** : le texte secondaire utilise l'Inter 14 (29 px) au lieu
   de 24–27 px, le corps l'Inter 16 (33 px) au lieu de 30–32 px (+10 à +16 %). Ces polices
   servent aussi aux écrans hérités ; leur remplacement sera décidé une fois tous les
   écrans passés en R3.
8. **Valeurs des cartes** : police d'affichage 39,6 px pour 37 px R3 (+7 %), une seule
   taille d'affichage embarquée.

À valider sur appareil : contraste du tramage de la barre de progression sur la carte
sombre, lisibilité des points de série (11 px), glyphe de recharge.

### 02 — Bibliothèque

Captures : `docs/orbitink-next/images/r3/02-library-*.png` (maquette R3 / avant / après).
Mise en page R3 active avec le thème BookOrbit sur liseuse tactile ; les thèmes hérités
gardent l'ancienne Bibliothèque.

Mis en œuvre : bandeau d'état, titre, filtres Tous / Non terminés / Terminés (segments
164 × 76), ligne de tri et bascule grille / liste, grille de couvertures deux colonnes
(tuiles 246 × 192 : couverture 108 × 132, titre, auteur, barre de progression), liste
existante sous le même en-tête, état vide avec action, barre de navigation. La grille
pagine par 4 livres sur l'A4 et 6 sur la Metalio (trois rangées dans la hauteur en plus).

Écarts justifiés :

1. **Bouton « Plus » (⋯)** à gauche de la recherche : R3 n'a qu'une action d'en-tête.
   Il ouvre le menu existant (recherche, réglages de la Bibliothèque, nouvelle analyse de
   la carte), sans quoi ces fonctions n'auraient plus d'accès.
2. **Sens du tri** : plus de bouton dédié ; il est en tête de la liste de tri, comme sur
   les liseuses à boutons.
3. **Compteur « N fichiers »** et titre du livre sélectionné au-dessus de la grille :
   retirés (absents de R3).
4. **Grille** proposée dans tous les tris (avant : seulement « Ouverts récemment »). Les
   couvertures viennent des miniatures déjà générées pour les livres récents ; les autres
   livres ont la couverture de remplacement (titre en capitales, pictogramme, auteur).
5. **Vue par défaut** : la liste reste la valeur par défaut des réglages existants
   (R3 : grille par défaut) pour ne pas changer les thèmes hérités ; le choix est mémorisé.
6. **État vide** : « Aucun livre récent » quand le tri « Ouverts récemment » est vide ;
   avec une recherche ou un filtre actif, le bouton devient « Réinitialiser le filtre »
   (spécification R3 « filtre vide »).
7. **Couvertures** recadrées au format R3 (108 × 132), plus carré que la plupart des
   couvertures : le haut et le bas peuvent être rognés.
8. **Metalio** : libellés des filtres en Inter 14 (« Non terminés » tient juste).

Coût mesuré (A4, firmware.bin) : 6 214 448 o (+5 056 o depuis l'Accueil R3), RAM statique
+8 o, réserve OTA 339 152 o.

À valider sur appareil : lisibilité des titres en Inter 10 gras sur la grille, contraste
du tramage des barres de progression, recadrage des couvertures, appui long sur une tuile
(menu du livre).
