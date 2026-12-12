# Matrice des écarts R3 — OrbitInk Next

Référentiel validé par le mainteneur le 11/12/2026 (22 h 14 UTC) : `design/orbitink-interface` au
commit `e08d8d7849b3cdfa93fa5a9f1fac092edd5d3f34`, consulté en lecture seule (rien n'en est
fusionné ni cherry-pické). Il remplace la R2 (matrice R2 conservée pour l'historique dans
[matrice-ecarts-r2.md](matrice-ecarts-r2.md)). Base comparée : `develop/orbitink-next` au
commit `c4ffeb4` (lot 4j), thème BookOrbit, simulateurs `eego-a4-simulator` (552×768) et
`metalio-4plus-simulator` (684×1216).

Sources lues : 90 maquettes SVG d'écrans et d'états (A4 et Metalio, EN et FR), 96 fichiers
JSON de géométrie (`technical-layouts/`), `specifications/00`–`14`, `components.md`,
`responsive-layouts.md`, `interactions.md`, `visual-acceptance.md`, `validation.md`,
`assets/icons/` (74 icônes × 5 tailles, `manifest.json`, `battery.md`), `assets/branding/`.

Légende : ✅ conforme · 🟡 partiel · ❌ absent · ⚠️ contrainte à résoudre.
Coordonnées en unités de référence A4 ; Metalio = arrondi(x × 684/552) sur les deux axes,
hauteur logique 981 unités (barre de navigation à y 1117).

## 0. Fondations

| Élément R3 | État actuel | Écart | Mise en œuvre |
| --- | --- | --- | --- |
| Fond `#FAFAF7`, encre `#202020`, filets `#B8B8B8` | Fond blanc, noir | Écran 1 bit | Fond blanc, encre noire ; filets noirs 2 px (le gris `#B8B8B8` en trame rendrait un filet pointillé) — écart justifié |
| Barre d'état 0–46 : heure à gauche (20 px / 600), Wi-Fi 20 px à x 402, pourcentage exact à x 430, batterie 26 px à 3 segments à x 496, recharge en glyphe séparé à x 376, filet à y 44 | Barre d'état du thème (horloge réglable, icône de batterie à barres continues) | Icônes, positions, 3 segments, Wi-Fi | Barre d'état OrbitInk partagée : seuils 0 / 1–33 / 34–66 / 67–100 %, tiret et icône « inconnue » si la mesure est invalide, éclair seulement si l'état du chargeur est connu |
| Titre d'écran 40 px Bold à y 52, sous-titre 19 px, action d'en-tête 76×76 (icône 26) | En-têtes par thème | Taille et composition | Composant `OrbitHeader` (titre, sous-titre, retour, action) |
| Navigation principale **Accueil / Bibliothèque / BookOrbit / Réglages**, filet y 688, marqueur actif 40×3, icônes 26 à y 701, libellés 19 px à y 732, cases 126×80 | Pied « < Accueil > » ; menu par balayage | Absente | `OrbitNavBar` (base du patch R2, destinations R3 : Stats → BookOrbit) ; statistiques depuis les tuiles de l'accueil |
| Carte de reprise sombre 504×220, couverture 132×194, texte blanc, pastille « Reprendre » | Carte claire | Inversion | Dessin en inverse (texte blanc sur noir), la carte entière = une seule cible |
| Carte métrique contour 2 px, rayon 8, icône + libellé + valeur 37 px | Filet supérieur (lot 4c) | Cadre, icône | Composant `OrbitCard` |
| Sélecteur segmenté 76 px (plein / contour) | Onglets de la Bibliothèque (lot 4i) | Style | `OrbitSegments` partagé (Bibliothèque, Statistiques, Annotations) |
| Boutons : primaire plein, secondaire contour, rayon 5, libellé 23 px, icône 26 indépendante | Variables | Style | `OrbitButton` |
| Rangées de liste 76–96 px, icône, titre, sous-titre, chevron, séparateur 2 px | Listes du thème | Style | `OrbitListRow` (Réglages, Annotations, Firmware, Diagnostics) |
| États vide / erreur : icône 48, titre, explication, action | Textes centrés | Composition | `OrbitEmptyState` |
| Icônes : famille R3 (trait 1,7 / 24), 26 px A4, 32 px Metalio, 20 px dans la barre d'état | Lucide/Tabler et bitmaps hérités | Famille différente | Conversion des seuls SVG utilisés (49 icônes sur l'A4) en bitmaps 1 bit avec `scripts/generate_icons.py` ; aucun moteur SVG |
| Logo officiel (livre + orbite) et mot « ORBITINK » | Logo de démarrage | À vérifier | Bitmap depuis `assets/branding` du référentiel, sans retouche |

### Typographie

Tailles des maquettes (em, A4) et polices réelles (`fontconvert.py` : ppem = pt × 150/72) :

| Rôle R3 (A4) | Occurrences | Police retenue A4 | Metalio (× 1,239) |
| --- | --- | --- | --- |
| 17–22 px, 400/600 (libellés, sous-titres, navigation) | ≈ 200 | Inter 10 (20,8 px) ; 17–18 px → Inter 8 (16,7 px) | Inter 14 / Inter 11 (existantes) |
| 23–26 px, 400/600/700 (corps, titres de rangée) | ≈ 95 | Inter 12 (25 px) régulier / gras | Inter 16 (existante) |
| 27–30 px, 700 (titre du livre, valeurs secondaires) | 11 | **Nouvelle** : Inter Bold 14 pt latine (29,2 px) | Inter Bold 18 pt latine (37,5 px) |
| 35–40 px, 700 (titres d'écran, grands nombres) | 43 | Police d'affichage Inter Bold 19 pt latine (39,6 px) ; remplace les chiffres 20 pt | Inter Bold 24 pt latine (50 px) |
| 48–60 px (dictionnaire, statistiques) | 6 | Police d'affichage 19 pt (écart documenté) | 24 pt |

Le poids 600 n'existe pas dans Inter embarqué : il est rendu en gras (700). Une seule
famille, Inter / Inter Bold. Coût estimé des deux polices latines : ≈ 25 Ko sur l'A4 (la
police d'affichage remplace les chiffres seuls actuels). Arbitrage résolu par la consigne
du 22 h 14 (« ne pas sacrifier la qualité pour quelques kilo-octets ») : la consigne du
20 h 34 sur Inter 14 Bold visait la R2.

## 1. Accueil (01-home : normal, vide, hors ligne)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Titre « Mes lectures » + sous-titre de salutation (« Bon après-midi ») + action Synchroniser 76×76 | 🟡 salutation en titre, synchro dans une tuile | En-tête R3 ; l'action lance la synchro existante et affiche le vrai résultat |
| Carte de reprise sombre : couverture, « EN COURS », titre 2 lignes 30 px, auteur 22 px, piste 7 px blanche, %, pastille « Reprendre », « Reste 3 h 12 » | 🟡 carte claire | Carte inverse, une cible ; pastille décorative |
| Tuiles Cette semaine (valeur + 7 barres) et Série (valeur + 7 points) 246×120, icônes calendrier / flamme | 🟡 widgets sans cadre | `OrbitCard` + données existantes ; ouvrent les statistiques |
| Objectif annuel 504×108 : icône, « 34 / 52 livres », %, piste | 🟡 | `OrbitCard` ; non configuré → pas de chiffre inventé |
| Ligne de synchro : icône succès / hors ligne + « Dernière synchro · 13:58 » | 🟡 tuile BookOrbit | Ligne R3 ; hors ligne : icône `wifi_off`, « Hors ligne · synchro 13:58 » |
| Metalio : « Autres lectures », 2 rangées (couverture, titre, auteur · %, chevron) | 🟡 | Rangées `OrbitListRow` avec couverture ; ouvrent le livre |
| Vide : icône livre 48, « Aucun livre ouvert », explication, bouton plein « Ouvrir la bibliothèque », tuiles à 0 | 🟡 | `OrbitEmptyState` |
| Pages personnalisées | ✅ | Conservées : la page 1 par défaut suit R3 ; les autres pages et mises en page restent (points de page au-dessus de la barre, écart justifié) |

## 2. Bibliothèque (02-library : normal, vide)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Titre + recherche 76×76 | 🟡 en-tête « < Library » avec 3 icônes | En-tête R3 ; actualiser et menu restent accessibles (menu « … » ou rangée de tri) |
| Segments Tous / Non terminés / Terminés 76 px | 🟡 onglets (4i) | `OrbitSegments` |
| Rangée « Ouverts récemment » (icône tri) + bascule Grille / Liste 2×76 | 🟡 tri dans une rangée, vue dans les réglages | Rangée de tri + bascule à l'écran |
| Grille 2 colonnes, cases 246×192, couverture 108×132, titre gras, auteur, piste | 🟡 grille seulement pour « récents » | Grille pour tous les tris, pagination, cache de couvertures existant (PSRAM 8 Mo de l'A4 à vérifier) |
| Vide : icône, « Aucun livre trouvé », « Importer un livre ou ouvrir BookOrbit », bouton « Ouvrir le catalogue » | 🟡 « No recent books » | `OrbitEmptyState` |

## 3. Catalogue BookOrbit (03-catalog : normal, hors ligne)

| Critère R3 | Avant (4h) | Correction |
| --- | --- | --- |
| Titre « BookOrbit » + « Parcourir et synchroniser » | 🟡 | En-tête R3 |
| Champ « Rechercher un livre » 504×68 | ✅ recherche en tête (liste) | Style champ |
| 4 tuiles 2×2 Auteurs / Séries / Collections / SmartScopes (icône, nombre, chevron) | ❌ liste groupée | Tuiles depuis les sections de la racine ; nombre inconnu → « — » |
| « Ajouts récents » : vignette, titre, auteur, bouton ↓ séparé 68×68 | ❌ | Section de la racine ; ↓ = téléchargement existant |
| « Toutes les catégories » | 🟡 | Ouvre l'ancienne liste complète |
| Hors ligne : icône, « BookOrbit hors ligne », « Consulter les livres en cache », « Réessayer » | 🟡 | `OrbitEmptyState` + cache existant |

## 4. Statistiques (04-statistics : normal, vide)

| Critère R3 | Avant (4f) | Correction |
| --- | --- | --- |
| En-tête retour + « Statistiques » | 🟡 | En-tête R3 (atteint depuis les tuiles de l'accueil et le menu) |
| Segments Semaine / Mois / Année | ❌ semaine seule | Semaine et Année (agrégats existants) ; Mois depuis `daily_minutes` si l'historique suffit, sinon désactivé avec raison |
| « 5 h 28 » 60 px + « Temps de lecture », « 47 m » + « Moyenne / jour » | 🟡 | Police d'affichage |
| Histogramme 7 barres avec graduations 0/30/60/90 et jours L–D | 🟡 barres sans axe | Graduations |
| Tuiles Terminés / Pages lues, ligne Objectif annuel | 🟡 | `OrbitCard` |

## 5. Menu du lecteur (05-reader)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Page intacte en haut, panneau bas 448 px (y 320 sur l'A4), titre « Lecture » + fermer 76×76 | 🟡 tiroir à onglets | Page d'entrée du tiroir en panneau R3 |
| 8 actions 2×4 (246×76) : Police, Disposition, Éclairage, Rafraîchir, Chapitres, Signets, Dictionnaire, Synchro | 🟡 onglets | Chaque action ouvre l'écran existant ; aucune fonction retirée (le reste dans « … » existant) |
| « Position dans le livre · 64 % » | ❌ | Ligne de pied |
| Capacité absente (éclairage, synchro) | 🟡 | Désactivé avec raison |

## 6. Dictionnaire (06-dictionary : définition, indexation)

| Critère R3 | Avant (4d) | Correction |
| --- | --- | --- |
| Écran « Dictionnaire » : surtitre « FRANÇAIS · SOURCE LOCALE », mot 48 px, nature, DÉFINITION, EXEMPLE, Historique / Changer source | 🟡 fenêtre sur la page | Restyler l'écran de définition ; n'afficher que ce que la source fournit |
| Indexation : icône, « Préparation du dictionnaire », 72 %, piste, « Indexation des entrées… », Annuler | 🟡 barre (4d) | Restyler avec la progression réelle |

## 7. Réglages (07-settings)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Racine en 7 rangées (icône, titre, description, chevron) : Affichage, Lecture, Commandes, BookOrbit, Système, Diagnostics, À propos | ❌ onglets | Racine R3 ; les listes actuelles deviennent les sous-pages, rien n'est retiré |
| Navigation principale | ❌ | `OrbitNavBar` |
| Risque | ⚠️ tests de fumée et d'intégration naviguent par onglets | Adapter les tests dans le même commit |

## 8. Diagnostics (08-diagnostics : normal, erreur)

| Critère R3 | Avant (1, 4e, 5f) | Correction |
| --- | --- | --- |
| Bandeau « Résumé de l'appareil » / « Erreur de synchro · détails » | 🟡 | Bandeau d'état réel (erreur de synchro connue, sinon résumé) |
| 4 cartes Batterie / Flash / RAM libre / PSRAM | 🟡 tuiles (4e) | `OrbitCard` |
| Rangées VCOM « 3 / 3 », BookOrbit « À jour / Erreur » | 🟡 | `OrbitListRow` |
| Exporter (plein) / Tests (contour) | 🟡 menu Actions | `OrbitButton` ; journal, historique, vérification de la synchro restent accessibles |

## 9. Annotations (09-annotations : normal, vide)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Segments Signets / Surlignés / Extraits | 🟡 listes séparées | Écran unique ; onglet masqué si le stockage n'existe pas |
| Rangées : icône, chapitre, extrait, chevron | 🟡 | `OrbitListRow` |
| « Retour à la lecture » | 🟡 | `OrbitButton` contour |
| Vide : icône signet, « Aucune annotation », « Ajouter un signet en lecture », « Retour au livre » | 🟡 | `OrbitEmptyState` |

## 10. Clavier (10-keyboard)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Champ encadré, aide, touches encadrées ≈ 45×62, 123/é, Espace, ⌫, Valider plein | 🟡 | Restyler sans changer les dispositions EN/FR ; exception de taille à valider sur l'appareil |

## 11. Mises à jour (11-firmware : normal, erreur)

| Critère R3 | Avant (5a–5e) | Correction |
| --- | --- | --- |
| Rangées Version installée / Canal / Version précédente, bouton plein « Rechercher une mise à jour », contour « Version précédente », note sur les données | 🟡 éléments dispersés dans Système | Écran « Mises à jour » regroupant les fonctions existantes |
| Erreur : « Échec de la vérification. Aucun firmware installé. » + « Relancer la vérification » | 🟡 | État d'erreur réel |

## 12. Audio (Metalio seulement)

Aucun lecteur ni matériel : rien à coder (lot 6, étude). R3 interdit les commandes non
fonctionnelles. ❌ par conception.

## 13. Démarrage et erreurs système (13-system)

| Critère R3 | Avant | Correction |
| --- | --- | --- |
| Logo officiel, « ORBITINK », « Your reading. In sync. », état réel en bas (« Démarrage… », « Carte SD non détectée ») | 🟡 | Restyler `BootActivity` et l'écran d'erreur de carte |

## 14. Portail web (14-web-portal : bureau, tablette, mobile)

| Critère R3 | Avant (4g) | Correction |
| --- | --- | --- |
| Barre latérale (bureau), menu repliable (mobile), cartes de la vue d'ensemble | 🟡 | CSS et gabarit `web/templates/base.html`, sans framework ; portail en anglais |

## Ordre de mise en œuvre

1. Fondations : polices (affichage 19/24 pt, titres 14/18 pt), icônes R3, barre d'état
   (batterie 3 segments, Wi-Fi, recharge), `OrbitHeader`, `OrbitNavBar`, `OrbitCard`,
   `OrbitSegments`, `OrbitButton`, `OrbitListRow`, `OrbitEmptyState` ; outil de comparaison
   maquette / avant / après.
2. Accueil (référence), puis Bibliothèque, Catalogue, Statistiques.
3. Menu du lecteur, Dictionnaire, Annotations.
4. Réglages, Diagnostics, Mises à jour.
5. Clavier, Démarrage, Portail web.
6. Galerie complète, matrice finale de conformité, mesures cumulées, liste de validation
   matérielle.

Chaque écran : commit séparé ; comparaison maquette R3 / avant / simulateur avec la même
carte de test, A4 et Metalio, EN et FR, états de la maquette et états supplémentaires
(textes longs, grande taille d'interface) ; cibles tactiles sans chevauchement ; mesures
flash, RAM, temps de rendu. Aucun écran n'est déclaré conforme sur la seule foi de la
compilation ou des tests.

## Contraintes et écarts prévisibles

- Écran 1 bit : gris R3 → noir pour le texte, trame pour les surfaces (pistes).
- Poids 600 rendu en gras ; tailles d'em arrondies aux polices embarquées (tableau
  ci-dessus) : les positions visées restent à ± 4 unités.
- Navigation : Statistiques sort de la barre (R3) mais reste atteignable (tuiles, menu).
- Les points de page des pages d'accueil personnalisées restent (fonction conservée).
- Simulateur Metalio : profil d'entrées A4 sur un écran 684×1216 ; ne valide ni le pilote
  EPDiy ni le tactile réel.
- Budget : réserve OTA A4 ≥ 300 000 o (marge actuelle 393 088 o) ; coût cumulé suivi
  depuis `c4ffeb4` par catégorie : polices, composants, ressources graphiques, écrans,
  portail.
