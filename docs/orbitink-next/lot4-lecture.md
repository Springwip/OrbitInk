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
simple. Capture : `docs/orbitink-next/images/sim-a4-next-in-series.png` (simulateur `eego-a4-simulator`, 552×768).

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
Capture : `docs/orbitink-next/images/sim-a4-sleep-timer.png` (simulateur `eego-a4-simulator`, 552×768).

À valider sur l'appareil : un minuteur de 15 min ; la reprise au début du chapitre
suivant au réveil ; aucun déclenchement pendant une synchro.

Limites : « Fin du chapitre » suit les sections de l'EPUB (un fichier de l'EPUB peut
regrouper ou couper des chapitres) ; lecteurs XTC et TXT : minutes seulement (le menu
n'existe que dans le lecteur EPUB).

## 4c — Design system : accueil compact (premier prototype)

Référence : branche `design/orbitink-interface` (7a00323), documents copiés dans
[`docs/design-system.md`](../design-system.md) et [`docs/interface-concept/`](../interface-concept/history/r1/README.md)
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

- **Chiffres tabulaires** (ajout après validation du mainteneur) : les chiffres, la virgule, le
  point et les deux-points sont les formes tabulaires d'Inter (`tnum`), figées dans une
  copie temporaire de la police avant conversion (`lib/EpdFont/scripts/freeze_tabular_figures.py`,
  appelé par `convert-builtin-fonts.sh`). Un nombre garde sa largeur quand ses chiffres
  changent. Coût : −160 o sur l'image A4 (les formes tabulaires n'ont pas de crénage, la
  table de crénage disparaît ; bitmaps +41 o à 20 pt). Test `DigitsAreTabular`.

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

*Captures du simulateur (`eego-a4-simulator`, dalle 552×768, et `metalio-4plus-simulator`,
dalle 684×1216 ; ces captures anciennes perdent 2 px sur chaque bord, rognés par le
simulateur), carte SD de test sans historique de lecture : les compteurs sont à zéro.*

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

## 4d — Dictionnaire : progression, arrêt, indexation au choix et à l'installation

Point de départ : le comportement validé sur l'A4 (f4e98f4) ne change pas. Un dictionnaire
sans index de bureau (`.oft`/`.cspt`) ni index rapide valide (`.qidx`) est toujours indexé
par le même code (`buildQuickIndex`, `delay(1)` toutes les 32 Ko, chien de garde intact) ;
la recherche, le format du `.qidx` et les fichiers produits sont identiques. Ce qui change :

- **Progression** : `buildQuickIndex` signale l'avancement (octets lus de `.idx` puis `.syn`,
  sur un seul total) au même rythme que ses pauses. Pendant la première recherche, la
  fenêtre « Indexation… Retour pour arrêter » remplace « Recherche… » et sa barre avance
  par pas de 5 % au plus toutes les 1,5 s (chaque mise à jour est un rafraîchissement
  partiel de l'écran).
- **Arrêt** : Retour pendant l'indexation arrêtait déjà la recherche ; c'est maintenant
  explicite à l'écran. Un arrêt ne laisse aucun `.qidx` partiel : la recherche suivante
  reprend l'indexation depuis le début (couvert par un test).
- **Indexation au choix** : choisir un dictionnaire dans Réglages > Lecteur > Dictionnaire,
  ou comme dictionnaire d'un livre, ouvre l'écran « Préparation du dictionnaire » (nom,
  barre de progression, Retour pour arrêter) quand un index manque. L'écran se ferme seul
  une seconde après « Dictionnaire prêt ». Un dictionnaire déjà indexé, ou livré avec
  son index de bureau, n'ouvre rien.
- **Indexation à l'installation** : un dictionnaire installé depuis le catalogue de modules
  est indexé juste après son téléchargement, avec la barre et le bouton d'annulation
  existants de l'installation. Annuler à ce moment garde le dictionnaire installé.
- En cas d'échec (carte pleine, fichier illisible), l'écran l'indique et rappelle que la
  première recherche réessaiera ; rien n'est perdu.

Mesures (environnement de build, pas l'appareil) :

| | EEGO A4 |
| --- | --- |
| Après 4c | 6 086 096 o |
| Après 4d | 6 091 488 o (+5 392 o) |
| RAM statique | +8 o |
| RAM dynamique | l'écran d'indexation (≈100 o + deux chaînes) n'existe que pendant l'indexation ; aucun tampon ajouté au scan |

Simulateur, dictionnaire synthétique de 2 000 000 d'entrées (`.idx` de 38 Mo, ordre de
grandeur du dictionnaire français validé) : indexation complète en 1,5 s sur la machine de
build, 7 813 échantillons, à la sélection comme à la première recherche. Ce temps ne dit rien
de l'A4 (≈42 s mesurées pour le dictionnaire français sur f4e98f4).

Tests : `DictionaryLookupTest`, 5 tests ajoutés (progression monotone jusqu'au total,
`.syn` compté dans la même barre, arrêt sans `.qidx` puis recherche qui termine le travail,
dictionnaire avec index de bureau sans indexation, dossier à un seul `.idx`) ; 46/46 avec
`DictZip`. `test_i18n` OK (6 chaînes, anglais et français).

![Indexation pendant la recherche, puis dictionnaire prêt](images/sim-a4-dictionary-indexing.png)

*Captures du simulateur `eego-a4-simulator` (552×768), dictionnaire de test : à gauche,
la fenêtre pendant la première recherche ; à droite, l'écran après le choix dans les
réglages. Le simulateur indexe trop vite pour capturer la barre en cours, et l'écran
d'indexation occupe la boucle principale qui prend aussi les captures.*

À vérifier sur l'A4 (avec le dictionnaire français, après avoir supprimé son `.qidx`) :

1. Réglages > Lecteur > Dictionnaire, choisir le dictionnaire : l'écran « Préparation du
   dictionnaire » s'affiche, la barre avance pendant ≈40 s, aucun redémarrage
   (`TASK_WDT`), puis « Dictionnaire prêt » et retour aux réglages.
2. Recommencer et appuyer sur Retour vers 30 % : retour immédiat, pas de `.qidx` ; la
   première recherche dans un livre montre « Indexation… Retour pour arrêter » et la barre,
   puis la définition.
3. Recherche suivante : ≈1,2 s comme avant, sans fenêtre d'indexation.
4. Installer un dictionnaire depuis le catalogue de modules : la barre continue après le
   téléchargement avec « Préparation du dictionnaire », puis l'installation se termine.
5. Journal : lignes `[DICT] Index at selection ... ready in N ms` (réglages) et `Indexing the dictionary before its first lookup` (recherche), `[PCAT] Index at install ...` (catalogue).

Limites : la barre avance par paliers de 5 % au plus toutes les 1,5 s pour ne pas ralentir
l'indexation par des rafraîchissements ; pas d'estimation du temps restant. L'indexation au
choix d'un livre précis ne se fait que si ce dictionnaire n'est pas déjà indexé.

## 4e — Design system : centre de diagnostic

Maquette : `docs/interface-concept/history/r1/mockups/08-diagnostics.svg`. En tête du centre de
diagnostic, un résumé en quatre tuiles au style de l'accueil (filet, libellé, grand chiffre
Inter Bold, ligne d'explication) : batterie (niveau, barre, tension ou « En charge »),
emplacement firmware (part occupée au dixième, barre, Kio libres), RAM interne libre (plus
grand bloc dessous) et PSRAM libre (barre sur le total). La liste détaillée reste dessous,
inchangée.

Choix : une barre seulement quand le tout est connu (pas de barre pour la RAM interne, dont
le total n'est pas remonté) ; une valeur indisponible s'affiche « - », jamais un chiffre
inventé ; pas de bandeau « Système opérationnel », que rien ne mesure. Les tuiles réutilisent
le dessin de l'accueil (`BookOrbitHomeTiles`), sans nouveau code de dessin.

| | EEGO A4 |
| --- | --- |
| Après 4d | 6 091 488 o |
| Après 4e | 6 093 280 o (+1 792 o) |
| RAM statique | +16 o |
| RAM dynamique | aucune : tuiles dessinées depuis l'instantané existant |

![Centre de diagnostic avec le résumé](images/sim-a4-diagnostics-summary.png)

*Capture du simulateur `eego-a4-simulator` (552×768, thème BookOrbit). Le simulateur ne
fournit ni RAM, ni PSRAM, ni emplacement firmware : ces tuiles montrent « - » et
« Simulé ». Seule la batterie a une valeur.*

À vérifier sur l'A4 : les quatre tuiles avec de vraies valeurs (RAM ≈ 150 Kio, PSRAM
≈ 7 Mio, emplacement firmware ≈ 93 %), lisibilité du chiffre à 1 px de filet, défilement
de la liste aux boutons, action « Banc d'essai » puis retour sans rémanence.

## 4f — Design system : statistiques

Maquette : `docs/interface-concept/history/r1/mockups/04-statistics.svg`. La page Statistiques par défaut
(thème BookOrbit) devient : la semaine en grand (total en chiffres Inter Bold, moyenne
par jour à droite, les sept jours en colonnes avec leurs minutes), puis les records (temps
total, pages, livres terminés, meilleure série), le relevé de l'année, et le surlignage du
jour du serveur (ou, sans lui, l'activité de l'appareil). Mise en page existante
« Lecture » (4×2, 4×1, 4×2, 4×1), aucune nouvelle mise en page.

Ce qui n'est pas repris de la maquette : le sélecteur Semaine / Mois / Année et la
comparaison « +18 % vs semaine précédente », faute de données par mois et de semaine
précédente dans ce que l'accueil calcule ; ils supposeraient un nouveau calcul, à décider
plus tard. Le badge, la date de fin prévue, les moments et les jours de la semaine ne sont
plus sur la page par défaut mais restent disponibles dans une page personnalisée ; une
page Statistiques déjà personnalisée ne change pas.

| | EEGO A4 |
| --- | --- |
| Après chiffres tabulaires | 6 135 584 o |
| Après 4f | 6 135 680 o (+96 o) |
| RAM statique | inchangée |

Tests : `BookOrbitHomePagesTest` mis à jour (23/23 : page par défaut avec et sans
surlignage). Le scénario d'intégration `HOME_TILE_SYNC` (synchro depuis la tuile BookOrbit)
visait le deuxième arrêt de l'ancien accueil : avec l'accueil « Essentiel » (4c), la tuile
BookOrbit est le troisième arrêt ; corrigé dans `test/integration/harness/sim.py`.

![Statistiques avant/après](images/sim-a4-stats-before-after.png)

*Captures du simulateur `eego-a4-simulator` (552×768, thème BookOrbit), données de lecture
inventées de la galerie (`scripts/readme_gallery.py`) : avant à gauche, après à droite.*

À vérifier sur l'A4 : lisibilité des minutes au-dessus des colonnes, colonne du jour en noir,
temps d'affichage de la page comparable (journal PERF de `eego_a4-debug`).

## 4g — Design system : vue d'ensemble du portail web

Maquette : `docs/interface-concept/history/r1/mockups/09-web-portal.svg`. La page d'accueil du portail
(toujours en anglais) s'ouvre sur « My device / Overview » puis trois cartes de synthèse :

- **Battery** : niveau, et la consommation en lecture quand le journal SD la fournit ;
- **Library** : nombre de livres d'après le dernier scan de la Bibliothèque (en-tête de
  l'index `library.idx` seulement, sans parcourir la carte) ; « N/A » tant que la
  Bibliothèque n'a jamais été ouverte ;
- **BookOrbit** : « No account », « N waiting » (livres en attente + positions parquées),
  « Last sync failed » si la dernière requête du journal a échoué, sinon « Up to date »,
  avec l'heure de la dernière synchro.

Dessous, **Recent activity** : les six dernières requêtes de `/.crossink/sync.log`, les plus
récentes d'abord, avec les mêmes libellés que l'écran Historique de synchro (2b) et l'heure
locale du navigateur ; un échec est en rouge. La carte « Device Status » passe à droite, la
carte Diagnostics reste en dessous, inchangée.

Côté firmware, `/api/diagnostics` ajoute `library.books` et `sync.recent` (méthode, route,
résultat et heure, uniquement les mots de la liste blanche du journal, rien sur les
livres). La lecture de la fin du journal est mise en commun : `SyncLog::readRecent()` et
`SyncLogEntry::parseTailNewestFirst()` servent à la fois au portail (2 Ko lus, 6 entrées,
≈ 0,6 Ko de tas pendant la requête) et à l'écran Historique de synchro (comportement
inchangé).

Ce qui n'est pas repris de la maquette : la barre latérale (les onglets actuels restent),
les événements autres que la synchro (index de bibliothèque, rapport exporté, langue) que
l'appareil ne journalise pas, et l'aperçu dessiné de l'appareil (la page Home Screen
montre déjà le vrai rendu).

| | EEGO A4 |
| --- | --- |
| Après 4f | 6 135 680 o |
| Après 4g | 6 138 288 o (+2 608 o, dont 1 713 o de page compressée) |
| RAM statique | inchangée |

Tests : `DiagnosticsTest` 32/32, dont deux nouveaux (`SyncLogEntry.ReadsATailNewestFirst`,
`SyncLogEntry.TailStopsAtTheRequestedCount` : ligne coupée, ligne vide, limite).

![Portail : maquette et vue d'ensemble](images/sim-a4-portal-overview.png)

*À gauche la maquette 09 (concept) ; à droite le portail servi par le simulateur
`eego-a4-simulator` (carte de la galerie, 12 livres inventés), avec un journal de synchro
de test ajouté pour la capture (dont un échec « no connection »).*

À vérifier sur l'A4 : `/api/diagnostics` répond toujours vite avec la Bibliothèque ouverte
puis fermée, nombre de livres égal à celui de la Bibliothèque, heures de l'activité
cohérentes avec l'écran Historique de synchro, carte BookOrbit « N waiting » après une
lecture hors ligne.

## 4h — Design system : racine du catalogue BookOrbit

Maquette : `docs/interface-concept/history/r1/mockups/03-catalog.svg`. La racine du catalogue garde
sa liste (mêmes rangées, même navigation aux boutons et au toucher), réorganisée :

- **Rechercher dans le catalogue** en tête, avec l'icône loupe, comme le champ de la
  maquette ;
- trois groupes titrés : **Livres** (les sections de livres du serveur dans son ordre,
  puis « À lire »), **Parcourir** (auteurs, séries, collections, SmartScopes,
  bibliothèques, dans cet ordre) et **Sur cet appareil** (« Sur l'appareil », « En cours
  de lecture ») ; les noms des sections viennent du serveur ;
- les compteurs passent de « Auteurs (20) » à un chiffre aligné à droite.

À l'ouverture, la sélection est sur la première section (en général « Continue
reading ») et non sur la recherche : Confirmer ouvre la même liste qu'avant, Haut
atteint la recherche. Les listes ouvertes depuis la racine, les facettes et leurs
compteurs ne changent pas.

Ce qui n'est pas repris de la maquette : la grille 2×2 de tuiles (elle demanderait une
navigation en deux dimensions dans un écran partagé avec les listes paginées, pour un
gain faible sur l'A4) et « Ajouts récents » avec bouton de téléchargement directement à
la racine (la section « Recently added » reste à un appui).

| | EEGO A4 |
| --- | --- |
| Après 4g | 6 138 288 o |
| Après 4h | 6 139 376 o (+1 088 o) |
| RAM statique | +8 o |

Tests : tests d'intégration du catalogue contre un vrai serveur BookOrbit (docker,
`test/integration`), les scénarios mis à jour pour le nouvel ordre : 10 sur 11 passent ;
`catalog_sort_filter` échoue de la même façon avec le firmware d'avant ce changement
(sélecteur de sens du tri), donc sans lien. Aussi passés : `catalog_large_local_list`
(navigation Haut vers « Sur l'appareil »), `catalog_download_index_migration`,
`home_download_returns_home`. `home_also_reading_link` échoue aussi avant ce changement
(le lien « Tout (N) » n'est plus au même arrêt depuis l'accueil Essentiel du 4c) : à
corriger dans le scénario. `check_translations` et `test_i18n` OK (trois clés EN + FR).

![Catalogue avant/après](images/sim-a4-catalog-before-after.png)

*Captures du simulateur `eego-a4-simulator` (552×768, thème BookOrbit), serveur BookOrbit
de la galerie (24 livres inventés) : avant à gauche, après à droite.*

À vérifier sur l'A4 : lisibilité des titres de groupe, défilement jusqu'à « En cours de lecture »
aux boutons et au doigt, Confirmer dès l'ouverture ouvre bien « Continue reading »,
recherche atteinte par Haut.

## 4i — Design system : onglets de statut de la Bibliothèque

Maquette : `docs/interface-concept/history/r1/mockups/02-library.svg`. Sous la ligne « Trier par »,
trois onglets : **Tous**, **Non terminés**, **Terminés** ; l'onglet actif est plein (noir,
texte blanc), sans gris tramé. Ils s'appliquent à tous les tris (récemment ouverts, titre,
auteur, série…) et à la recherche, et le choix est gardé.

Pas de nouveau réglage : les onglets réutilisent le filtre existant « afficher les livres
terminés » (clé `libraryHideFinishedBooks`), qui gagne une troisième valeur : 0 tous,
1 masquer les terminés (comme avant), 2 terminés seulement (nouveau). L'interrupteur des
réglages de la Bibliothèque reste un interrupteur (masquer ou non les terminés).
Un livre est « terminé » comme ailleurs dans l'application (marqué terminé, statistiques
du livre).

Retour à la version précédente (5c) : une version d'avant lit la valeur 2 comme invalide,
revient à « Tous » et réenregistre ; rien d'autre n'est touché.

Ce qui n'est pas repris de la maquette : l'onglet « En cours » au sens « commencé » (le
filtre existant distingue terminé / non terminé, pas « jamais ouvert »), la grille de
couvertures par défaut (elle existe pour les livres récemment ouverts, réglage Vue en
grille) et l'en-tête « Ma collection ». Les onglets sont tactiles uniquement (les deux
liseuses visées ont un écran tactile) ; aux boutons, le filtre reste dans les réglages de
la Bibliothèque.

| | EEGO A4 |
| --- | --- |
| Après 4h | 6 139 376 o |
| Après 4i | 6 140 192 o (+816 o) |
| RAM statique | inchangée |

Tests : le test de fumée du simulateur (`scripts/run_simulator_smoke_test.py`, qui couvre
l'aller-retour des réglages de la Bibliothèque, mis à jour pour la valeur 3 invalide)
s'arrête plus tôt, au retour à l'accueil depuis le tiroir du lecteur, avec ce changement
comme avec le firmware du 4h : défaut antérieur, en cours d'analyse, il ne valide donc
pas encore ce lot ; `check_translations` et `test_i18n` OK (une clé EN + FR, deux
reprises de clés existantes). Essai au simulateur : un livre marqué terminé depuis le menu
du livre, puis les trois onglets en tri « récemment ouverts » et en tri par titre.

![Bibliothèque : onglets de statut](images/sim-a4-library-status-tabs.png)

*Captures du simulateur `eego-a4-simulator` (552×768), carte de test à quatre livres dont
« La Saga, tome 1 » marqué terminé : avant, puis Tous, Terminés, Non terminés.*

À vérifier sur l'A4 : temps de passage à « Terminés » ou « Non terminés » sur une grande
bibliothèque en tri par titre (chaque livre EPUB lit ses statistiques sur la carte, comme
le filtre existant), lisibilité de l'onglet actif, appui précis sur les onglets.

## 4j — Bilan de session

Statut : Implémenté · Tests automatiques · Simulateur. Appareil : à valider.

Quand on ferme un livre EPUB après au moins une minute de lecture comptée, l'accueil
affiche une fois le **bilan de la session** : titre du livre, temps de lecture, pages
lues, progression (« de 32 % à 41 % ») et temps restant estimé pour finir le livre, ou
« Terminé » si le livre est marqué terminé. Un appui sur n'importe quel bouton ou sur
l'écran le ferme et laisse l'accueil tel quel.

Réglage : Réglages > Système > Statistiques de lecture > **Bilan de session** (activé
par défaut, visible seulement quand les statistiques de lecture sont activées).

Les chiffres sont ceux des statistiques, pas un second calcul :

- temps de lecture : le temps que `commitReadingSession` ajoute aux statistiques pendant
  la session (pauses et inactivité exclues, même seuil d'inactivité) ;
- pages lues : les pages avancées après le temps de lecture minimal d'une page
  (`totalPagesTurned`), donc pas les pages feuilletées ;
- progression : celle de la première page affichée et celle de la page au moment de
  fermer ;
- temps restant : l'estimation du lecteur, enregistrée à la fermeture.

Fonctionnement : le lecteur dépose le bilan en RAM (`SessionSummary`, données statiques,
aucune allocation, rien sur la carte) ; le gestionnaire d'activités l'affiche par-dessus
l'accueil seulement, comme « Nouveautés ». Un livre fermé vers la Bibliothèque ou vers
l'écran de synchronisation le montre au retour à l'accueil. La mise en veille et
l'ouverture d'un autre livre l'effacent : on ne le voit pas au réveil. L'écran attend que
le bouton qui a fermé le livre soit relâché avant d'accepter un appui.

Limites : EPUB uniquement (les lecteurs XTC et TXT n'ont pas ce suivi de session) ; une
session est celle de l'ouverture du livre jusqu'à sa fermeture : un redémarrage du
lecteur au milieu (changement de police qui recharge le livre) la coupe en deux.

Mesures : image EEGO A4 6 160 512 o (+4 000 o par rapport au lot 5f), RAM statique
+152 o (le bilan en attente et les compteurs du lecteur). Aucun accès à la carte : l'écran
se dessine en une fois avec des données déjà en mémoire.

Code : `src/activities/reader/SessionSummary.{h,cpp}`,
`SessionSummaryActivity.{h,cpp}`, `EpubReaderActivity::offerSessionSummary()`,
`ActivityManager` (affichage par-dessus l'accueil), `SleepActivity` (effacement).
Chaînes `STR_SESSION_*` (anglais, français).

Tests : `test/session_summary` (6 tests : seuil d'une minute, remise unique, effacement,
pourcentages) ; simulateur EEGO A4, thème BookOrbit : un livre ouvert depuis l'accueil,
dix pages tournées en une centaine de secondes, Retour : bilan « 1 min, 9 pages, de 0 % à
15 %, 17 min restantes », puis un appui ramène l'accueil. Sur une liseuse tactile, une ligne sous le bilan dit comment le
fermer (les aides des boutons y sont masquées). Test de fumée du simulateur : réussi.

![Bilan de session](images/sim-a4-session-summary.png)

*Captures du simulateur `eego-a4-simulator` (552×768), carte de test de la galerie avec un
livre d'essai à la place du livre en cours, en anglais et en français.*

À vérifier sur l'A4 : appui pour fermer juste après le bouton Retour (pas de fermeture
involontaire), temps de lecture cohérent avec l'écran des statistiques du livre.

## Suite du lot

| Fonction | Statut | Remarque |
| --- | --- | --- |
| Bilan de session | Implémenté (4j) | |
| Profils de lecture nommés | Planifié | surcharges par livre existantes |
