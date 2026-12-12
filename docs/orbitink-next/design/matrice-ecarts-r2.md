# Matrice des écarts R2 — OrbitInk Next

Référentiel : `design/orbitink-interface` au commit `a68a34f88363d2b41319b8d82aca825ad11684bd`
(lecture seule, jamais fusionné ni cherry-pické). Base comparée : `develop/orbitink-next` au
commit `82e0f9c` (lot 5f), environnements `eego_a4` et `eego-a4-simulator`, thème BookOrbit,
carte de la galerie (`scripts/readme_gallery.py`, données fictives réservées aux tests).
Langues : anglais et français (décision du mainteneur du 11/12/2026, 20 h 01 UTC : pas de PT2,
malgré la mention de PT2 dans R2).

Légende : ✅ conforme · 🟡 partiellement conforme · ❌ absent · ⚠️ contrainte technique.
Coordonnées en unités de référence 552 (portrait A4) ; la Metalio les multiplie par
684/552 = 1,239 en largeur **et** en hauteur, et dispose d'une hauteur logique de 981 unités
(responsive-layouts.md).

## 0. Fondations communes (avant tout écran)

| Élément R2 | État actuel | Écart | Correction prévue |
| --- | --- | --- | --- |
| Échelle physique : marge 24 / 30 px, écart 12 / 15, action ≥ 76 / 95, navigation 80 / 100 | Métriques par thème (`UIThemeTokens.h`, `BaseTheme::densityScaledMetrics()`), mises à l'échelle par `ORBITINK_UI_PX` ; marges 20–28, rangées 56–64 | 🟡 valeurs proches mais pas les jetons R2 ; aucune constante unique | Jetons R2 partagés `OrbitInkTokens` (marge, écart, action, nav, piste 7 px, filet 2 px), A4 et Metalio, utilisés par tous les écrans refaits |
| Typo : titre 42 Bold, corps 26, secondaire 20, chiffres 40 Bold | A4 : Inter 8/10/12 (17/21/25 px), Inter Bold 20 pt chiffres seuls (42 px) ; Metalio : Inter 11/14/16, chiffres 28 pt (58 px) | 🟡 corps et secondaire conformes ; titre 42 et chiffres 40 n'existent que pour les chiffres | Police d'affichage Inter Bold 20 pt latine (titres + chiffres) : faite dans le patch mis en pause (+14,9 Ko). Metalio : passer de 28 pt à 25 pt (52 px, conforme R2, moins de flash) |
| Titre de livre 30 Bold (accueil) | Pas d'Inter 14 Bold sur l'A4 | ⚠️ taille absente | Inter 12 Bold (25 px), écart documenté ; alternative : Inter 14 Bold sur l'A4 (≈ +20 Ko), à décider sur appareil |
| Surtitres 18–19 px, gris #555 | SMALL = Inter 8 (17 px) | 🟡 | SMALL en capitales, noir (1 bit : le gris tramé est illisible pour du texte) ; écart documenté |
| Gris des pistes et filets (#ddd, #aaa) | Noir, gris tramé possible pour les surfaces | 🟡 | Piste : gris clair tramé (surface, pas de texte) ; filets 2 px noirs ou tramés selon lisibilité sur appareil |
| Barre d'état 46 px : heure si connue, batterie | Barre d'état du thème (horloge réglable, batterie) | 🟡 | Défaut : horloge à gauche, batterie à droite, filet à 46 ; pas d'heure inventée sans RTC |
| Navigation principale 4 destinations (Accueil, Livres, Stats, Réglages), 80 px, marqueur actif, accessible aux boutons | Pas de barre : pied « < Accueil > » de pages, menu par balayage | ❌ | Barre partagée `OrbitNavBar` (icônes tracées d'après les chemins SVG de R2, 26 px, cases 126 px), masquée en lecture ; focus physique inclus ; présente sur Accueil, Bibliothèque, Catalogue, Stats, Réglages |
| Icônes | Tabler ou bitmaps hérités | 🟡 | Icônes générées depuis les chemins SVG de R2 (maison, `|||\`, barres, curseurs, flèche de téléchargement, chevron, fermer) à 26/32 px, une seule fois, en bitmaps 1 bit |
| Cibles tactiles ≥ 76 px, sans chevauchement | Variable (rangées 56–64) | 🟡 | Contrôle systématique des rectangles (audit dans chaque comparaison) |
| États vides / erreur / chargement / hors ligne | Partiels | 🟡 | Chaque écran refait les couvre ; captures dédiées |
| Données de démonstration réalistes, hors firmware | Carte de galerie (24 livres, 1 utilisateur) ; statistiques partielles | 🟡 | Enrichir la carte de test : couvertures réelles en proportion, plusieurs livres en cours, titres longs, 64 %, objectif annuel, historique de synchro ; uniquement dans `scripts/` et `test/` |
| Galerie de comparaison maquette / avant / après, EN + FR, deux appareils | Galerie README A4 EN | 🟡 | `scripts/r2_review.py` : rend la maquette R2 à taille native, la capture « avant » et « après », les assemble avec étiquettes « simulateur » |

## 1. Accueil (01-home)

Maquette : statut 0–46, titre « Mes lectures » 42 + surtitre « REPRENDRE LA LECTURE », bloc
livre 132–352 (couverture 130×184, titre 2 lignes, auteur, piste 7 px, %, temps restant),
filet, deux tuiles encadrées 246×108 (Cette semaine / Série), objectif annuel + piste,
dernière synchro, navigation 80. Metalio : en plus « Autres lectures » (2 couvertures + nombre).

| Critère | Avant (82e0f9c) | Patch mis en pause | Écart restant | Correction |
| --- | --- | --- | --- | --- |
| Composition éditoriale | ❌ grille de widgets encadrés, salutation « Bonsoir, Camille », pied de pages | 🟡 proche (date en surtitre, titre, bloc livre, règles) | Surtitre « REPRENDRE LA LECTURE » sous le titre (pas de date) ; pas d'icône de synchro dans l'en-tête | Suivre R2 : titre, surtitre, plus de date |
| Bloc livre | 🟡 couverture + titre + chapitre + barre | 🟡 sans cadre, barre plate | Couverture 130×184 à x 24, texte à x 176, titre 2 lignes, auteur gris, piste 7 px à y 272, % gras et « 3 h 12 restantes » | Recaler sur les coordonnées R2 |
| Métriques | ❌ semaine + graphique, série + points | 🟡 valeurs en grand, sans cadre | R2 : tuiles **encadrées** 246×108 (filet 3 px gris, angles droits) | Tuiles encadrées 2 px |
| Objectif annuel | 🟡 « Objectif 2026 19 sur 24 livres » + barre | ✅ | — | Garder |
| Dernière synchro | 🟡 tuile BookOrbit | ✅ ligne simple | — | Garder ; l'action Synchroniser reste accessible (bouton/stop) |
| Autres lectures | Tuile pleine largeur | Retirée | R2 : absente sur A4, présente sur Metalio (2 couvertures max) | Metalio seulement, si données |
| Navigation | ❌ | 🟡 barre 4 onglets + points de page | R2 sans points de page | Points de page seulement s'il y a plusieurs pages, au-dessus du filet ; à justifier (pages personnalisées conservées) |
| Pages personnalisables | ✅ | ✅ | — | Conserver (page 1 éditoriale, autres pages = widgets) |
| États vides | 🟡 | 🟡 « Aucun livre ouvert » | R2 : une action « Ouvrir la bibliothèque » ; 0 h / 0 jour ; objectif non configuré | À faire |

## 2. Bibliothèque (02-library)

Maquette : titre, sélecteur segmenté Tous / Non terminés / Terminés (76 px, actif plein noir),
« Récemment ouverts » + « Liste / Grille », grille 2 colonnes de couvertures 116×150
(pas 258×212) avec titre gras et auteur, pagination, navigation 80.

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Sélecteur de statut | 🟡 onglets de statut (lot 4i) | Style : segments encadrés, actif inversé, 76 px | Composant `SegmentedSelector` partagé |
| Grille de couvertures | 🟡 n'existe que pour le tri « lus récemment » avec le réglage Grille | R2 : grille = mode de présentation pour tous les tris, 2 colonnes | Étendre la grille à tous les tris, 2 colonnes, cache de couvertures existant (`CoverRegionCache`, PSRAM) ; A4 sans PSRAM ? à vérifier |
| Bascule Liste / Grille | Réglage dans les paramètres | R2 : bascule dans l'écran | Action en-tête |
| Navigation | ❌ | Barre absente | `OrbitNavBar` |
| États | 🟡 | Vide, filtre vide, couverture absente (titre), auteur inconnu | À faire |

## 3. Catalogue BookOrbit (03-catalog)

Maquette : recherche pleine largeur, 2×2 tuiles 246×76 « Auteurs · 248 / Séries · 74 /
Collections · 12 / SmartScopes · 6 », « Ajouts récents » avec vignette, titre, auteur et bouton
de téléchargement séparé, « Toutes les catégories », navigation.

| Critère | Avant (lot 4h) | Écart | Correction |
| --- | --- | --- | --- |
| Recherche en premier | ✅ | Style : champ encadré 76 px | Restyler |
| Tuiles de catégories 2×2 avec nombres | ❌ liste groupée (« Parcourir ») | Grille absente | Tuiles à partir des sections existantes de `plugin/catalog/root` (nombres déjà reçus) ; « — » si inconnu |
| Ajouts récents avec téléchargement | ❌ (« Recently added » est une ligne) | Liste absente | Section « recently added » de la racine (2 à 3 livres), bouton ↓ = transfert vérifié existant |
| Toutes les catégories | 🟡 tout est dans la liste | Doit devenir une page secondaire | Ancienne liste conservée derrière ce bouton |
| Hors ligne / sans compte | 🟡 | Libellé « contenu en cache », ouverture de la configuration | À faire |
| Libellés serveur (« Continue reading ») | ⚠️ textes du serveur en anglais | Hors firmware | Documenter ; traduire les identifiants connus si stables |

## 4. Statistiques (04-statistics)

Maquette : sélecteur Semaine / Mois / Année, 8 h 24 + « Temps de lecture », moyenne/jour à
droite, histogramme 7 barres L–D avec ligne de base, 2 tuiles (Jours de suite, Pages lues),
« 1 livre terminé ».

| Critère | Avant (lot 4f) | Écart | Correction |
| --- | --- | --- | --- |
| Sélecteur de période | ❌ | Semaine seule pour l'instant | Semaine et Année avec les agrégats existants (`daily_minutes`, `GlobalReadingStats`) ; Mois si les données journalières suffisent, sinon désactivé avec explication |
| Hiérarchie (grand chiffre + graphique) | 🟡 page de widgets (Semaine, totaux, année en grille, citation) | Collage dense | Écran dédié selon R2 ; l'ancien reste comme page d'accueil personnalisable |
| Tuiles secondaires | 🟡 | Format tuile 246×108 | Composant `MetricTile` partagé avec l'accueil |
| Zéro vs indisponible | 🟡 | À distinguer | « — » + raison |

## 5. Lecteur EPUB, menu contextuel (05-reader)

Maquette : page intacte en haut ; panneau bas (à partir de y 448) « Lecture » + fermer 76×76,
8 actions en 2×4 (Police, Disposition, Éclairage, Rafraîchir, Chapitres, Signets,
Dictionnaire, Synchro), « Position : 64 % ».

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Panneau contextuel bas | 🟡 tiroir à onglets (`EpubReaderDrawerActivity`) | Composition différente (onglets en bas, listes) | Nouvelle page d'entrée du tiroir : grille 2×4 de boutons encadrés, chaque action ouvre l'onglet/l'écran existant (rien n'est retiré) |
| Fermer, position | 🟡 | Bouton × 76 et « Position : 64 % » | À faire |
| Échelle d'interface grande | ⚠️ | Pagination des actions | À faire |
| Sans éclairage / sans synchro | 🟡 | Action désactivée avec raison | À faire |

## 6. Dictionnaire (06-dictionary)

Maquette : écran plein « Dictionnaire », source « FRANÇAIS · SOURCE LOCALE », mot 42 Bold,
nature grammaticale si présente, « DÉFINITION », texte, « EXEMPLE » si présent, actions
Historique / Changer de source.

| Critère | Avant (lot 4d) | Écart | Correction |
| --- | --- | --- | --- |
| Présentation | ❌ fenêtre surgissante sur la page | Écran éditorial absent | `DictionaryDefinitionActivity` (existe) restylé selon R2 ; la fenêtre courte reste une option |
| Structure lexicale | ⚠️ le format ne sépare pas toujours nature / exemple | Ne rien inventer | Afficher seulement ce que la source fournit |
| Indexation | ✅ progression réelle + arrêt (lot 4d) | Style | Restyler |

## 7. Réglages (07-settings)

Maquette : 7 rangées de catégories (titre + description + chevron) : Affichage, Lecture,
Commandes, BookOrbit, Système, Diagnostics, À propos ; navigation.

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Catégories en rangées | ❌ onglets Affichage / Lecteur / Ctrl. / Système | Structure différente | Page racine en rangées ; les listes actuelles deviennent les sous-pages (même grammaire de rangée) |
| Descriptions | ❌ | — | Clés EN/FR |
| Risque | ⚠️ le test de fumée et les scénarios d'intégration naviguent par onglets | — | Adapter les tests dans le même commit |

## 8. Diagnostics (08-diagnostics)

Maquette : bandeau d'état, 2×2 tuiles Batterie / Flash / RAM libre / PSRAM, rangées
Calibration VCOM, BookOrbit, actions Exporter / Benchmarks.

| Critère | Avant (lots 1, 4e) | Écart | Correction |
| --- | --- | --- | --- |
| Tuiles 2×2 | 🟡 tuiles du centre de diagnostic | Format et ordre | `MetricTile` |
| Bandeau « Système opérationnel » | ❌ | Pas de critère de santé établi | Bandeau seulement avec critères mesurables (ex. : erreurs du journal, VCOM, synchro) ; sinon pas de badge (R2 l'interdit sans critère) |
| Actions bas d'écran | 🟡 | Style boutons plein / contour | Restyler |
| Vérifier la synchro (5f) | ✅ nouvel écran | Grammaire de rangées | Restyler |

## 9. Annotations (09-annotations)

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Onglets Signets / Surlignés / Extraits | 🟡 listes séparées (signets, extraits) | Pas d'écran unique à onglets | Écran à sélecteur segmenté réutilisant les listes existantes ; « Surlignés » seulement si le stockage existe, sinon masqué |
| Rangées 96 px (extrait, chapitre) | 🟡 | Style | Restyler |

## 10. Clavier (10-keyboard)

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Champ encadré + clavier en bas, touches encadrées ~50 px, 123/é, Espace, ⌫, Valider | 🟡 `KeyboardEntryActivity` | Style et disposition | Restyler sans changer les dispositions ; exception de taille documentée (5,1 mm) |

## 11. Gestion du firmware (11-firmware)

| Critère | Avant (lots 5a–5e) | Écart | Correction |
| --- | --- | --- | --- |
| Écran « Mises à jour » : version, canal, version précédente, boutons | ❌ actions dispersées dans Système | Écran unique absent | Regrouper : rangées d'information + « Rechercher une mise à jour » (plein) + « Version précédente » (contour) + avertissement « les données ne sont pas restaurées » |

## 12. Audio Metalio (12-audio)

Étude seulement (lot 6) : aucun lecteur, aucune API vérifiée, aucun matériel. ❌ par
conception ; R2 interdit d'afficher des commandes non prises en charge. Rien à coder avant
l'arrivée de l'appareil.

## 13. Démarrage, veille, récupération (13-system)

| Critère | Avant | Écart | Correction |
| --- | --- | --- | --- |
| Marque centrée « ORBITINK » + devise, état réel en bas | 🟡 logo de démarrage | Typo et position | Restyler `BootActivity` ; veille inchangée (couverture choisie) |
| Récupération / carte absente | 🟡 | États distincts | Vérifier et aligner |

## 14. Portail web (14-web-portal)

| Critère | Avant (lot 4g) | Écart | Correction |
| --- | --- | --- | --- |
| Barre latérale ≥ 900 px, 216–240 px | ❌ navigation en haut | Absente | CSS seulement (`web/templates/base.html`), sans framework |
| Tablette, mobile < 600 px avec menu | 🟡 | Menu repliable | CSS + quelques lignes de JS existant |
| Vue d'ensemble 3 cartes + événements réels | 🟡 (lot 4g) | Disposition 2:1 | Restyler |

## Ordre de mise en conformité

1. Fondations : jetons R2, police d'affichage (A4 20 pt, Metalio 25 pt), icônes R2, barre de
   navigation, `MetricTile`, `SegmentedSelector`, outil de comparaison, carte de test enrichie.
2. Accueil A4 puis Metalio (base : patch mis en pause, recalé sur R2).
3. Bibliothèque (grille), Catalogue (tuiles + ajouts récents), Statistiques (périodes).
4. Menu de lecture, Dictionnaire, Annotations.
5. Réglages (racine en catégories), Diagnostics, Firmware.
6. Clavier, Démarrage / récupération, Portail web.

Chaque écran : commit séparé, comparaison maquette / avant / après (A4 et Metalio, EN et FR,
états normal, vide, erreur), mesures flash / RAM / temps de rendu (simulateur = temps hôte),
tests et test de fumée, liste de vérification sur l'A4. Aucun écran n'est déclaré terminé sur
la seule foi de la compilation ou des tests.

## Contraintes connues

- Simulateur Metalio (`metalio-4plus-simulator`) : profil d'entrées A4 avec un écran
  684×1216 et `ORBITINK_UI_DENSITY_HIGH`, donc les mêmes polices que l'image Metalio
  (Inter 11/14/16, chiffres 28 pt) ; ses captures valent pour la mise en page Metalio, pas
  pour le pilote EPDiy ni le tactile réel.
- Écran 1 bit : pas de texte gris ; les gris R2 deviennent noir (texte) ou trame (surfaces).
- Budget : 32 Kio visé pour l'interface ; le patch accueil mis en pause coûte déjà 26,7 Ko,
  surtout la police d'affichage latine. Tout dépassement sera mesuré et justifié.
- Marge OTA A4 actuelle : 397 072 o (minimum fixé : 300 Ko).
