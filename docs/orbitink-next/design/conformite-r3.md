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
| 02 | Bibliothèque (grille, liste, filtres, vide, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 57a1c1d |
| 03 | Catalogue BookOrbit, racine (normal, hors ligne, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | (ce lot) |
| 04 | Statistiques (semaine, mois, année, sans lecture, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 02468a6 |
| 05 | Panneau de lecture (A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | c6086cf |
| 06 | Dictionnaire (définition, entrée longue, indexation terminée, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 2091fd7 |
| 07 | Réglages, racine (7 catégories, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous ; listes de réglages inchangées | a5b5aef |
| 08 | Diagnostics (normal, erreur de synchro, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | b2c6686 |
| 11 | Mises à jour du firmware (normal, choix du canal, échec, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | a157348 |
| 09 | Annotations (signets, extraits, vide, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 76923b3 |
| 10 | Clavier (lettres, symboles, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous | 50c8b09 |
| 13 | Démarrage et veille par défaut (écran de marque, nouveau logo, A4 + Metalio, EN + FR) | Conforme, écarts listés ci-dessous (erreur carte SD comprise) | 213c11d |
| 14 | Portail web (Vue d'ensemble, barre latérale, en-tête et menu mobiles, bureau / tablette / mobile) | Conforme, écarts listés ci-dessous ; autres pages du portail dans le nouveau cadre ; anglais et français | cb44a65, portail bilingue (ce lot) |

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

### 03 — Catalogue BookOrbit (racine)

Captures : `docs/orbitink-next/images/r3/03-catalog-*.png` (maquette R3 / avant / après).
Même condition que la Bibliothèque : thème BookOrbit sur liseuse tactile ; les thèmes
hérités et les sous-niveaux du catalogue gardent l'affichage existant.

Mis en œuvre : bandeau d'état, titre et accroche, champ de recherche, quatre cartes de
facettes (pictogramme selon la section, nombre du tableau de bord ou tiret, chevron),
étagère « Ajoutés récemment » (rangées qui tiennent : 1 sur l'A4, 3 sur la Metalio ;
titre, auteur, case de téléchargement), lien « Toutes les catégories », état hors ligne
(pictogramme, message, bouton Réessayer), barre de navigation. Les boutons physiques
déplacent un cadre de sélection sur les mêmes cibles.

Navigation : Bibliothèque et Réglages depuis la barre ; quand le Wi-Fi est actif (ou
après un démarrage réseau), la liseuse redémarre en silence comme aujourd'hui puis ouvre
directement l'écran demandé (`silentRestartToLanding`), sinon l'écran s'ouvre tout de suite.

Écarts justifiés :

1. **Noms de catégories** : fournis par le serveur, donc en anglais même en français.
2. **Couvertures de l'étagère** : couverture de remplacement ; la racine ne télécharge pas
   de couvertures (une requête par livre et plusieurs secondes d'attente au démarrage).
3. **Rangée « Ajoutés récemment »** : ouvre la liste « Ajoutés récemment » ; la case de
   droite télécharge le livre (ou l'ouvre s'il est déjà sur la carte). Pas d'écran de
   détail (absent de R3).
4. **Bouton hors ligne** : « Réessayer » (R3 : « Réessayer la connexion », trop long sur
   l'A4 en français).
5. **Sous-niveaux** (listes, facettes, recherche) : affichage existant, R3 n'en a pas de
   maquette.
6. **Confirmer à l'entrée** active la recherche (première cible) au lieu d'ouvrir la
   première section.
7. **Metalio** : textes plus gros que la maquette (même taille physique que l'A4).
8. **Toutes les catégories** : liste complète des sections de la racine (y compris celles
   déjà en cartes) ; Retour revient aux cartes.

Coût mesuré (A4, firmware.bin) : 6 221 008 o (+6 560 o depuis la Bibliothèque R3), réserve
OTA 332 592 o.

À valider sur appareil : retour au catalogue puis à la Bibliothèque après redémarrage
silencieux, lisibilité des nombres des cartes, zone tactile de la case de téléchargement.

### 13 — Démarrage et veille (écran de marque)

Captures : `docs/orbitink-next/images/r3/13-brand-*.png` (maquette R3 / avant / après).
Nouveau logo officiel (mainteneur, 12/12/2026) : fichiers de marque repris tels quels de `main`
(`assets/branding/`, copie sélective, sans fusion). La marque monochrome est en noir pur :
rendu 1 bit sans tramage.

Mis en œuvre (thème BookOrbit sur liseuse tactile) : marque officielle dans son carré R3
(184 px à (184, 236) sur l'A4, 228 px à (228, 425) sur la Metalio), mot-symbole ORBITINK,
devise, état « Démarrage… » au démarrage. La veille par défaut reprend la même composition
sans la ligne d'état, sombre ou claire selon le réglage. Thèmes hérités : même mise en page
qu'avant, avec la nouvelle marque 120 px.

Écarts justifiés :

1. **Maquette R3** dessinée avec l'ancienne marque ; la nouvelle la remplace à géométrie
   identique (consigne du mainteneur).
2. **Mot-symbole** en Inter Bold 19 (39,6 px) sur l'A4 au lieu de 48 px : seule police de
   titre embarquée ; une police de 48 px coûterait ~10 Ko pour un seul mot.
3. **Gris** de la devise rendu en noir (règle monochrome R3).
4. **Pas de numéro de version** au démarrage (R3 n'en a pas ; Réglages > À propos le donne).
5. **Veille** : R3 n'a pas de maquette ; composition du démarrage sans l'état. Les images
   personnalisées et la couverture du livre restent prioritaires comme avant.
6. **Carte SD absente ou illisible** (13-system-error, captures
   `13-sd-error-a4.png`) : écran de marque avec « Erreur de carte SD » en ligne d'état et
   l'explication existante (cause réelle et marche à suivre) entre la devise et l'état,
   en police courante, ou petite si elle ne tient pas : jamais coupée. Sans carte les
   réglages ne sont pas lus : le thème par défaut (OrbitInk) et l'anglais s'appliquent,
   comme sur l'appareil. Écart : l'état dit « Erreur de carte SD » et non « Carte SD non
   détectée », car la même page couvre aussi la carte illisible et le volume non monté.
7. **Écran de démarrage** non capturable au simulateur (il est remplacé avant la première
   capture) ; il appelle la même fonction que la veille avec la ligne d'état.
8. **Orientation** : la marque 120 px générée par le script de `main` était tournée de 90°
   (le blit `drawImage` ne fait pas pivoter l'image) ; le script la pré-tourne désormais.
   La marque R3 est dessinée pixel par pixel (`drawIcon`), droite quelle que soit
   l'orientation.

Portail web : `web/assets/logo.png` remplacé par la marque 64 px de `main` (inversée en mode
sombre par le CSS existant) ; mise en conformité R3 du portail avec l'écran 14.

Coût mesuré (A4, firmware.bin) : 6 225 504 o (+4 496 o ; marque 184 px 4 232 o), RAM
statique inchangée, réserve OTA 328 096 o. Metalio : marque 228 px (6 612 o).

À valider sur appareil : orientation et netteté de la marque au démarrage et en veille
(A4), contraste en veille sombre.

### 04 — Statistiques

Captures : `docs/orbitink-next/images/r3/04-statistics-*.png` (maquette R3 / avant / après).
Nouvel écran (`StatisticsActivity`), ouvert depuis les cartes « Cette semaine » et « Série »
de l'Accueil R3 (thème BookOrbit, tactile), Retour vers l'Accueil. L'ancien écran
« Statistiques de lecture » (par livre, moments de la journée, tous les appareils) reste
accessible par le menu.

Mis en œuvre : en-tête avec retour, sélecteur Semaine / Mois / Année (toucher ou boutons),
temps de lecture de la période et moyenne par jour écoulé, graphique à l'échelle réelle
(zéro en bas, trois paliers choisis selon la plus haute barre : minutes pour la semaine et
le mois, heures pour l'année), cartes Terminés et Pages lues, objectif annuel. Metalio :
cartes « Session moy. » et « Meilleure série » en plus, et barre de l'objectif (maquette
Metalio). Les minutes viennent des mêmes données que l'Accueil (serveur BookOrbit + lecture
locale pas encore envoyée).

Écarts justifiés :

1. **Terminés et Pages lues** : totaux de toujours, marqués « au total ». Les statistiques
   ne gardent pas ces compteurs par période ; R3 interdit de calculer des valeurs absentes.
2. **Carte « Cette semaine » de l'Accueil** : compte désormais la semaine civile (lundi à
   aujourd'hui), comme l'écran Statistiques ; elle comptait les 7 derniers jours, ce qui
   donnait deux « semaines » différentes.
3. **Mois** : une barre par jour, repères 1, 8, 15, 22, 29 ; **Année** : une barre par mois
   (R3 n'a que la maquette Semaine).
4. **Grands nombres** en Inter Bold 19 (40 px) au lieu de 60 px ; moyenne au format R3 de
   l'Accueil (« 47 min » au lieu de « 47 m »).
5. **Lignes de grille** pointillées (gris R3 sans équivalent 1 bit).
6. **Sans date connue** (horloge jamais réglée) : message à la place des périodes.
7. **Année** : dans les derniers jours de décembre, la fenêtre de 52 semaines peut ne plus
   contenir les premiers jours de janvier ; l'année ne compte alors que les jours connus.
8. **Pas de barre de navigation** : conforme à la maquette (écran secondaire).

Coût mesuré (A4, firmware.bin) : 6 230 912 o (+5 408 o), RAM statique +32 o, réserve OTA
322 688 o.

À valider sur appareil : lecture du graphique (barres fines du mois), cohérence des totaux
avec BookOrbit après synchro.

### 05 — Panneau de lecture

Captures : `docs/orbitink-next/images/r3/05-reader-*.png` (maquette R3 / avant / après).
Thème BookOrbit sur liseuse tactile : le tiroir du lecteur EPUB s'ouvre sur le panneau
« Lecture » (haut à y 320 sur l'A4, 448 px au-dessus du bas sur la Metalio), la page reste
visible au-dessus ; un toucher sur la page ferme le panneau. Thèmes hérités et liseuses à
boutons : tiroir inchangé.

Actions (chacune ouvre la commande existante) : Police → onglet Police du tiroir,
Disposition → onglet Mise en page, Éclairage → panneau de lumière (celui du glissement
depuis le haut), Rafraîchir → rafraîchissement complet de la page (comme l'action de
l'appui long), Chapitres → table des matières, Signets → liste des signets, Dictionnaire →
recherche d'un mot, Synchro → synchro BookOrbit (sans compte : réglages BookOrbit). Retour
depuis un onglet revient au panneau ; Retour sur le panneau le ferme.

Écarts justifiés :

1. **Bouton « Plus » (⋯)** à gauche de Fermer : ouvre les autres onglets du tiroir (Plus,
   Position, Réglages : aller à %, page stable, défilement auto, signet sur la page,
   extraits, statistiques, notes, réglages du livre…), sans quoi ces fonctions n'auraient
   plus d'accès (règle R3 « toutes les fonctions avancées restent disponibles »).
2. **Actions indisponibles** (pas de signet dans ce livre, pas de dictionnaire, pas
   d'éclairage) : contour pointillé et sans action (R3 : « désactiver »).
3. **Signets** ouvre la liste ; ajouter un signet reste dans « Plus » et dans le geste
   habituel.
4. **Libellés** en Inter 12 gras (23 px R3) et icônes 26 / 32 px comme le reste de R3.
5. **Lecteur TXT** : menu inchangé (R3 ne décrit que l’EPUB ; le lecteur XTC a depuis été retiré).

Coût mesuré (A4, firmware.bin) : 6 235 680 o (+4 768 o), RAM statique +16 o, réserve OTA
317 920 o.

À valider sur appareil : ouverture du panneau d'éclairage depuis le panneau, netteté du
rafraîchissement, retour exact à la page après chaque action.

### 06 — Dictionnaire

Captures : `docs/orbitink-next/images/r3/06-dictionary-*.png` (maquette R3 / avant / après).
Thème BookOrbit sur liseuse tactile en portrait : la définition s'affiche en plein écran
(avant : fenêtre modale sur la page). Bandeau d'état, flèche Retour et titre
« Dictionnaire », ligne source (nom du dictionnaire et page « 2/3 » quand l'entrée est
longue), mot en Inter Bold, filet, « DÉFINITION », puis le texte du dictionnaire paginé
(glissement vertical, boutons de page) au-dessus de Historique et Changer source.
Thèmes hérités, liseuses à boutons et paysage : modale inchangée.

Actions : Retour (flèche ou bouton) revient au mot précédent de la chaîne de recherche
puis au livre ; Historique ferme la définition et ouvre l'historique des mots du livre
(celui du menu) ; depuis l'historique, il y revient simplement ; Changer source ouvre le
sélecteur de dictionnaire existant et relance la recherche ; appui long sur un mot de la
définition le cherche à son tour (inchangé). Indexation (`DictionaryIndexActivity`, au
choix ou à l'installation d'un dictionnaire) : icône 48 / 60 px, état, pourcentage en
grands chiffres, piste de progression, détail, bouton Annuler (arrêt sans perte : la
première recherche termine l'index) ; échec : explication et bouton Retour.

Écarts justifiés :

1. **Pas de ligne « nature » ni de bloc « EXEMPLE »** : R3 impose « structure fournie par la
   source uniquement » ; les dictionnaires StarDict donnent un texte libre (souvent la
   nature en tête). Le filet et « DÉFINITION » remontent sous le mot (y 262 / 277), le texte
   commence à y 326.
2. **Mot en Inter Bold 39,6 px** (taille des titres) au lieu de 52 px : une seule taille de
   police d'affichage embarquée. Si le mot contient un caractère absent d'Inter (grec,
   API…) ou dépasse la largeur, il passe dans la police de la définition.
3. **Ligne source** : nom du dossier du dictionnaire (« Pocket English ») au lieu de
   « ANGLAIS · SOURCE LOCALE » (la langue n'est pas connue du firmware), et numéro de page
   à droite quand il y en a plusieurs.
4. **Créer un extrait** (bouton de la modale) devient l'icône surligneur à droite du titre,
   présente seulement quand la recherche vient d'une page de livre.
5. **Historique** grisé en pointillé quand aucun livre n'est associé ; Changer source de même
   quand le sélecteur n'est pas disponible.
6. **Texte de la définition** dans la police de lecture du livre (ou celle choisie pour le
   dictionnaire), comme avant : les dictionnaires contiennent des caractères qu'Inter
   n'a pas.
7. **Indexation pendant la première recherche** (dictionnaire jamais indexé) : reste la
   fenêtre « Indexation… Retour pour arrêter » sur la page ; l'état R3 plein écran est celui
   de l'indexation au choix du dictionnaire. L'état « en cours » ne se capture pas au
   simulateur (indexation synchrone) : seule la fin est montrée.

Coût mesuré (A4, firmware.bin) : 6 239 344 o (+3 664 o), RAM statique +8 o, réserve OTA
314 256 o. Plein écran : pas de redessin de la page du livre derrière la définition.

À valider sur appareil : rafraîchissement à l'ouverture et au retour au livre, appui long
sur un mot de la définition, Historique depuis le livre, indexation d'un gros dictionnaire
(barre et Annuler).

### 09 — Annotations

Captures : `docs/orbitink-next/images/r3/09-annotations-*.png` (maquette R3 / avant / après,
données de test). Thème BookOrbit sur liseuse tactile en portrait : les listes de signets et
d'extraits deviennent un seul écran « Annotations » à onglets (le bouton Signets du panneau
de lecture, les menus du lecteur et les éléments enregistrés de l'accueil y mènent). Rangées
R3 : icône, chapitre en gras, sous-titre d'une ligne (signet : position % et extrait de
texte ; extrait : début du texte), chevron, filet ; bouton « Retour à la lecture » en bas.
Thèmes hérités, liseuses à boutons et paysage : listes inchangées.

Actions : toucher un signet ou un extrait ouvre le livre à la position enregistrée ; appui
long = suppression avec confirmation (signet) ou menu d'actions avec Supprimer (extrait),
comme avant ; glissement vertical = page suivante / précédente ; onglet = l'autre liste ;
flèche Retour = écran précédent (menu du lecteur s'il en vient) ; Retour à la lecture = le
livre directement (depuis les éléments enregistrés de l'accueil : ouvre le livre). Un extrait
dont le chapitre a changé (« orphelin ») affiche son texte et la raison au lieu d'ouvrir.

Écarts justifiés :

1. **Deux onglets au lieu de trois** : R3 « type de surlignage non pris en charge masqué ».
   Un extrait est le surlignage de ce firmware (BookOrbit le synchronise comme tel) ;
   l'onglet « Surlignés » ferait doublon. Chaque onglet prend la moitié de la largeur.
2. **Titre de rangée = chapitre**, sous-titre = position et texte : les données de test R3
   (« Chapitre 3 », « Le début du voyage… ») ont la même structure.
3. **État vide par type** (« Pas encore de signets » / « Pas encore d'extraits ») au lieu de
   « Aucune annotation » : l'écran montre un type à la fois. Le panneau de lecture garde son
   bouton Signets en pointillé quand le livre n'en a pas.
4. **Numéro de page** (« 2/3 ») à droite du bouton Retour à la lecture quand la liste dépasse
   une page (4 rangées sur l'A4, 7 sur la Metalio).
5. **Focus boutons** : contour autour de la rangée choisie, seulement après un appui sur un
   bouton physique.

Coût mesuré (A4, firmware.bin) : 6 244 272 o (+4 928 o, dont l'illustration surligneur
48 / 60 px), RAM statique +8 o, réserve OTA 309 328 o.

À valider sur appareil : saut exact au signet / à l'extrait, appui long pour supprimer,
rafraîchissement au changement d'onglet.

### 07 — Réglages

Captures : `docs/orbitink-next/images/r3/07-settings-*.png` (maquette R3 / avant / après,
simulateur). Thème BookOrbit sur liseuse tactile en portrait : Réglages s'ouvre sur les sept
catégories R3 (titre « Réglages », sous-titre « Personnalisation », rangées icône / titre /
sous-titre / chevron / filet aux coordonnées du JSON, barre de navigation avec Réglages
actif). Thèmes hérités, liseuses à boutons et paysage : les quatre onglets, inchangés.

Correspondance des catégories (aucun réglage retiré, aucun déplacé) :

| Rangée R3 | Ouvre |
|---|---|
| Affichage | onglet Affichage |
| Lecture | onglet Lecteur |
| Commandes | onglet Commandes |
| BookOrbit | écran des réglages BookOrbit (compte, serveur, synchro) |
| Système | onglet Système complet (toutes ses entrées, y compris firmware) |
| Diagnostics | sous-menu Système > Diagnostics |
| À propos | nouvelle liste : Rechercher une mise à jour, Canal, Mise à jour par carte SD, Version précédente, Notes de version, À propos |

Actions : toucher une rangée ou Confirmer ouvre la catégorie ; Retour (bouton, flèche de
l'en-tête ou touche Accueil) depuis la liste d'une catégorie revient aux catégories, sur la
rangée d'où l'on vient ; Retour depuis les catégories ferme Réglages comme avant. Les
sous-menus gardent leur retour habituel vers leur liste parente. La barre de navigation
mène à Accueil, Bibliothèque et Catalogue (réglages enregistrés avant de partir).

Écarts justifiés :

1. **Listes des catégories au style actuel** : R3 ne dessine que la racine (« Category rows
   preserve every existing setting in subsections »). L'en-tête prend le nom de la catégorie,
   la bande d'onglets disparaît ; les rangées, valeurs, interrupteurs et fenêtres de choix
   sont ceux d'avant, pour ne rien perdre ni casser. Leur mise au style R3 relève de la
   revue graphique globale.
2. **Firmware présent deux fois** : les entrées firmware restent dans Système (chemins
   connus, tests de fumée) et sont regroupées sous À propos comme le veut R3.
3. **Pas de barre de navigation quand Réglages s'ouvre depuis le panneau de lecture**
   (règle R3 : jamais de navigation principale dans le lecteur) ; Retour y revient au panneau.
4. **Focus boutons** : contour autour de la rangée choisie, seulement après un appui sur un
   bouton physique ; un toucher n'ouvre pas la catégorie avec une ligne surlignée.
5. **Gauche / Droite** dans une catégorie passent encore d'un onglet à l'autre (Affichage,
   Lecture, Commandes, Système), comme avant ; le titre suit.

Coût mesuré (A4, firmware.bin) : 6 248 672 o (+4 400 o), RAM statique +24 o, réserve OTA
304 928 o (plancher 300 Ko : voir la décision en attente sur la place en flash).

À valider sur appareil : temps d'ouverture de Réglages (une page de moins à dessiner
qu'avant), retour depuis chaque catégorie, sortie par la barre de navigation.

### 08 — Diagnostics

Captures : `docs/orbitink-next/images/r3/08-diagnostics-*.png` (maquette R3 / avant / après,
simulateur). Thème BookOrbit sur liseuse tactile en portrait : Réglages > Diagnostics >
Centre de diagnostic s'ouvre sur l'écran R3 : carte de synthèse, quatre chiffres (batterie,
flash = occupation de l'emplacement firmware, RAM libre, PSRAM libre), lignes VCOM et
BookOrbit, boutons Exporter (rapport) et Tests (benchmarks). Thèmes hérités et liseuses à
boutons : écran inchangé.

État d'erreur : si la dernière ligne du journal de synchro est un échec (pas de connexion,
authentification, erreur serveur, interruption…), la carte devient « Erreur de synchro ·
détails » avec l'icône d'alerte, la ligne BookOrbit affiche « Erreur » ; toucher la carte
ouvre l'historique de synchro. Sinon, la carte ouvre la liste détaillée d'avant (13 lignes,
journal, carte SD, serveur, dernier démarrage, dernier benchmark), dont Retour revient au
résumé.

Écarts justifiés :

1. **Tirets dans le simulateur** : flash, RAM et PSRAM n'existent pas dans le simulateur ;
   l'écran montre « - » plutôt qu'un chiffre inventé. Sur l'A4, valeurs réelles.
2. **Valeur VCOM** : « n / 3 » = mesures prises sur 3 (calibrée ou partielle), « x mV » quand
   la valeur est fixée, « Erreur » si la mesure a échoué, « 0 / 3 » avant la première.
3. **Ligne BookOrbit** : « À jour », « N en attente » (livres à envoyer), « Erreur » ou
   « Aucun compte ».
4. **Effacer les données de diagnostic** reste accessible par Confirmer (menu d'actions
   complet) et dans la liste détaillée ; pas de bouton à l'écran, comme dans la maquette.
5. **Résultat d'une action** (« Rapport enregistré », « En cours… ») affiché dans la carte de
   synthèse jusqu'à l'action suivante.

Coût mesuré (A4, firmware.bin) : 6 253 552 o (+4 880 o), RAM statique +16 o, réserve OTA
300 048 o : le plancher de 300 000 o est atteint. Les écrans suivants attendent la décision
sur la place en flash.

À valider sur appareil : chiffres réels (batterie, flash, RAM, PSRAM), VCOM après trois
mises en veille, export du rapport et benchmarks depuis les deux boutons.

### 10 — Clavier

Captures : `docs/orbitink-next/images/r3/10-keyboard-*.png` (maquette R3 / avant / après sur
l'A4, maquette / après sur la Metalio, simulateur). Thème BookOrbit sur liseuse tactile en
portrait : barre d'état, retour et titre en police d'affichage, champ encadré de 80 px de
référence à y 132, touches blanches encadrées (coins de 5 px, 4 px entre touches, 6 px entre
rangées) dans une bande de 310 px finissant à 30 px du bas (la Metalio garde l'espace en
plus au-dessus, comme sa maquette à y 795), touche Valider/Done en noir. Les claviers EN
(QWERTY) et FR (AZERTY), les accents au long appui, la page symboles, la saisie des mots de
passe et des URL, la navigation par boutons et le curseur sont ceux d'avant. Thèmes hérités
et liseuses à boutons : clavier inchangé.

Écarts justifiés :

1. **Rangée de chiffres** : retirée comme sur la maquette ; les chiffres sont sur la page
   « ?123 », qui les affiche en première rangée.
2. **Majuscule et effacement** : la maquette n'a pas de touche Maj. ; elle est gardée
   (sémantique existante du clavier, exigée par la spécification), avec l'effacement à côté
   d'elle sur la 3e rangée comme dans les tables du SDK, au lieu de la rangée du bas.
3. **Touches en minuscules** : les libellés suivent la casse saisie (Maj. affiche les
   majuscules), au lieu de majuscules fixes.
4. **Texte d'aide sous le champ** : absent, l'appelant ne fournit qu'un titre ; le titre
   dit déjà ce qu'on saisit.
5. **Touche de langue** : affichée quand plusieurs dispositions sont activées (FR + EN),
   comme avant.

Coût mesuré (A4, firmware.bin) : 5 562 592 o (+1 776 o), RAM statique +8 o, réserve OTA
991 008 o.

À valider sur appareil : précision des touches compactes (environ 5 mm de large), long
appui pour les accents, saisie d'un mot de passe Wi-Fi.

### 11 — Mises à jour du firmware

Captures : `docs/orbitink-next/images/r3/11-firmware-*.png` (maquette R3 / avant / après,
simulateur). Thème BookOrbit sur liseuse tactile en portrait : Réglages > À propos ouvre
l'écran R3 « Mises à jour » : version installée (version et commit), canal de mise à jour,
version précédente, bouton principal « Rechercher une mise à jour », bouton « Version
précédente » et la note sur les données utilisateur. Toucher la ligne Canal ouvre le choix
du canal (stable, candidates, manuel). Le bouton « … » de l'en-tête (ou Bas) ouvre la liste
firmware complète d'avant (mise à jour depuis la carte SD, notes de version, À propos),
dont Retour revient à l'écran R3. Thèmes hérités et liseuses à boutons : liste inchangée.

État d'erreur : quand la recherche échoue, l'écran garde la même composition, remplace les
boutons par « Échec de la mise à jour. Aucun firmware n'a été installé. » et un bouton
« Relancer la vérification » ; Retour revient aux Réglages.

Écarts justifiés :

1. **Version précédente « — »** : l'écran n'interroge pas l'autre emplacement OTA à
   l'affichage (lecture de la partition à chaque ouverture) ; l'état réel est montré par
   l'écran « Version précédente » d'avant, ouvert par le bouton.
2. **Message d'échec** : le texte vient de la cause réelle (« Échec de la mise à jour »,
   « Pas de connexion »…) suivie de « Aucun firmware n'a été installé », plutôt que
   « Vérification échouée » fixe.
3. **Canal** : les trois canaux existants (stable, candidates, manuel par carte SD) au lieu
   de « Bêta » de la maquette, qui n'existe pas dans le firmware.

Coût mesuré (A4, firmware.bin) : 6 199 472 o (+4 496 o), RAM statique +24 o, réserve OTA
354 128 o. Test de fumée du simulateur réussi.

À valider sur appareil : recherche réelle d'une mise à jour (Wi-Fi), échec sans réseau,
changement de canal, bouton Version précédente quand l'autre emplacement est valide.

### 14 — Portail web

Captures : `docs/orbitink-next/images/r3/14-portal-*.png` (maquette R3 / après en bureau
1280 × 820, tablette 768 × 1080 et mobile 390 × 1200, menu mobile ouvert, autres pages ;
navigateur Chromium sur le portail réel du simulateur, données de démonstration du
simulateur). Toutes les pages du portail partagent le cadre R3 : barre latérale encre de
240 px à partir de 900 px de large (marque, « Device management », six destinations de
50 px au pas de 58 px avec icône de 24 px, appareil connecté en bas), en dessous un
en-tête de 68 px avec un bouton menu de 54 × 48 qui déplie la même liste (Échap ou un lien
la referme et rend le focus au bouton), marges de 20 px, sur-titre « My device » et titre
de 34 px. Vue d'ensemble : cartes batterie (icône 3 segments selon le pourcentage),
bibliothèque et BookOrbit en 3 / 2 / 1 colonnes de 98 px avec 14 px d'écart, activité
récente (journal de synchro réel, icônes synchro / statistiques / erreur, heure locale du
navigateur) et état de l'appareil en 64 : 36 sur bureau, empilés sinon, puis le bouton
« Export system report » (génère le rapport puis le télécharge, comme avant). Aucun
cadriciel, aucune ressource externe ; icônes R3 en masques CSS dans `/style.css` (servi
une fois et mis en cache). Portail bilingue anglais / français (voir ci-dessous).

Écarts justifiés :

1. **Destinations BookOrbit et Mises à jour** : absentes de la barre latérale. Le portail
   n'a ni page BookOrbit (le compte se règle sur la liseuse) ni mise à jour du firmware par
   le navigateur (elle se fait sur la liseuse, écran 11) ; la spécification demande de
   masquer ou d'expliquer une destination sans route existante. « Diagnostics » mène à la
   carte Diagnostics de la Vue d'ensemble, qui en est l'emplacement réel.
2. **« Fonts » au lieu de « Fonts & languages »** : la page ne gère que les polices.
3. **Logo** : la marque officielle actuelle (`/logo.png`, inversée sur fond encre) plutôt que
   celle de la maquette, comme sur la liseuse.
4. **Notes sous les valeurs** : chaque carte garde sa ligne de contexte réelle (consommation
   en lecture, « As of the last Library scan », heure de la dernière synchro) ; une valeur
   absente s'affiche « N/A » avec la raison.
5. **État de l'appareil** : en plus du modèle et de la version, les lignes d'avant (numéro
   de série, Wi-Fi, adresse IP, mémoire libre) et le lien vers l'aperçu de l'écran
   d'accueil ; la carte Diagnostics complète (journal SD, mémoire, image firmware, VCOM,
   batterie, synchro, serveur, dernier démarrage, téléchargements) reste sous le bouton
   d'export : aucune fonction retirée.
6. **Police** : Inter si le navigateur l'a, sinon la police système (pas de police web
   embarquée, pour la taille du firmware).

Coût mesuré : pages et feuille de style compressées +5 331 o (gzip -9 comme la CI) ; A4
firmware.bin 5 568 080 o (+5 488 o avec l'écran d'erreur de la carte SD), RAM statique
inchangée, réserve OTA 985 520 o ; Metalio 5 592 562 o, réserve 961 038 o.

À valider sur appareil : ouverture du portail depuis un téléphone et un ordinateur, menu
mobile, export du rapport, temps de chargement des pages sur le Wi-Fi réel.

**Portail bilingue (décision du mainteneur du 12/12/2026, 17:05Z).** Captures :
`14-portal-i18n-desktop.png`, `14-portal-i18n-tablet-mobile.png`,
`14-portal-i18n-pages-fr.png` (portail réel du simulateur, Chromium, 1280 / 768 / 390 px,
anglais et français). Les pages restent écrites une seule fois, en anglais (référence et
secours) ; un dictionnaire français partagé (`web/i18n/fr.json`, ~500 entrées dont des
motifs `{}` pour les textes construits autour d'une valeur) est servi une fois en gzip à
`/lang/fr.json` et appliqué par un moteur commun (`web/assets/i18n.js`, servi à
`/i18n.js`, mis en cache) à tous les textes, libellés, boutons, boîtes de dialogue et
messages ajoutés ensuite par les scripts. Langue par défaut : celle de la liseuse
(`/api/status`) ; boutons EN / FR dans la barre latérale (et le menu mobile), choix gardé
par le navigateur sans changer la langue de la liseuse. Les textes envoyés par la liseuse
(noms et options des réglages…) suivent la langue du portail grâce à
`I18n::ScopedLanguage`, propre à la tâche du serveur web. Sans `/i18n.js` ou sans
dictionnaire, le portail reste en anglais et fonctionne. Vérifié : aucun texte anglais
restant sur les cinq pages en français (relevé automatique Playwright sur le portail réel),
aucun défilement horizontal à 1280 / 768 / 390 px, aucune nouvelle erreur de console,
langue de la liseuse détectée, bascule EN ↔ FR (réglages renvoyés en français par la
liseuse). Page Fichiers affichée 84 ms après le début du chargement en français sur le
simulateur (DOM prêt à 47 ms ; la page reste masquée au plus 1,5 s le temps de traduire).
Restent anglais par choix : la signature « Your reading. In sync. » (anglaise aussi sur la
liseuse), les noms de fichiers et de dossiers, les identifiants techniques, et le bouton
de choix de fichier que le navigateur dessine dans sa propre langue.

Coût mesuré : dictionnaire 9 753 o et moteur 1 349 o compressés, environ 430 o par page
(bouton de langue, secours), soit +13 871 o de ressources web ; A4 firmware.bin
5 582 528 o (+14 448 o), réserve OTA 971 072 o, RAM statique inchangée (129 368 o) ;
Metalio 5 607 086 o (+14 524 o), réserve 946 514 o, RAM statique inchangée (134 340 o).
Aucune RAM de la liseuse pour la traduction : le dictionnaire est analysé par le
navigateur.

Tests : `scripts/test_web_i18n.py` (couverture du français : textes HTML, libellés,
messages des scripts, erreurs ; bonne forme du dictionnaire) et test natif
`I18nScopedLanguageTest` (langue par requête, sans effet sur les autres tâches).


## Revue globale de fin de R3 (12/12/2026)

Galeries refaites sur les simulateurs du commit de la revue : `images/r3/gallery-{a4,metalio}-{en,fr}.png`
(12 écrans par appareil et par langue ; simulateur, jamais une validation matérielle).
Chaque écran a été relu dans les deux langues et sur les deux appareils : composition,
hiérarchie, icônes, barre d'état, barre de navigation, textes tronqués, textes restés en
anglais.

Écarts trouvés et corrigés :

1. **Catalogue BookOrbit en français** : les rubriques de la racine (Authors, Series,
   Collections…) gardaient le titre anglais envoyé par le serveur. Les rubriques connues
   (`recent`, `continue-reading`, `all-books`, `authors`, `series`, `collections`,
   `libraries`) prennent maintenant le nom de la liseuse dans sa langue (Auteurs, Séries,
   Collections, Bibliothèques…) ; une rubrique inconnue garde le titre du serveur, et
   « SmartScopes », nom propre de BookOrbit, reste tel quel. Coût : A4 +320 o, Metalio
   +340 o, RAM statique +8 o (A4) / +16 o (Metalio).
2. **Capture du dictionnaire en français** : la galerie française utilisait une carte de
   test réglée en anglais (l'écran était donc en anglais). Nouvelle carte de test
   française : l'écran affiche bien « Dictionnaire », « DÉFINITION », « Historique »,
   « Changer source ». Pas de défaut du firmware.

Constats sans correction :

- Diagnostics, tuiles Flash, RAM libre et PSRAM : « – » sur le simulateur, qui ne fournit
  ni partition ni PSRAM ; à vérifier sur l'appareil (valeurs réelles attendues).
- Aucun texte tronqué ni chevauchement relevé sur les 48 captures ; les libellés français
  les plus longs (« Non terminés », « Rechercher une mise à jour ») tiennent sur les deux
  appareils.
