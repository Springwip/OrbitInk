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
| 01 | Accueil (normal, vide, hors ligne, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | (ce lot) |
| 02–14 | Autres écrans | À faire, ordre de la matrice des écarts | — |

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
