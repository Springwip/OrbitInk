# OrbitInk Next — audit préalable et feuille de route technique

Branche de travail : `develop` (nommée `develop/orbitink-next` jusqu'au 13 décembre 2026, partie de `beta` 3414592
le 11 décembre 2026 pour disposer des deux cibles). Les lots y sont livrés en commits distincts ; les alphas, bêtas et
RC sont construites depuis `develop`, aucune fusion vers `main` sans accord du mainteneur (voir
[cycle de développement](../cycle-de-developpement.md)).

Ce document est le résultat de l'audit demandé avant toute implémentation. Il distingue ce qui existe déjà, ce qui
demande seulement une amélioration, ce qui est nouveau, et ce qui dépend d'une évolution du serveur BookOrbit.

## 1. Contexte des chantiers parallèles

| Chantier | Contenu | Conséquence pour OrbitInk Next |
| --- | --- | --- |
| PR #4 `chore/drop-legacy-device-code` | Retrait du code Picco, Sticky, X4 Classic, X3 ; suppression de `site/`, `nix/`, `Testing/`, FUNDING ; actions Node 24 | Ne rien ajouter sous `#if` de ces appareils ; ne pas recréer les dossiers supprimés. Le code X4 et X4 Pro reste tant qu'il n'existe pas de profil simulateur EEGO A4. |
| PR #5 `fix/eego-a4-vcom-history` | SDK 8e9bf29 (VCOM mesuré à la demande), `HalDisplay::vcomCalibrationDue()` / `calibrateVcom()`, 5 correctifs amont | Le diagnostic VCOM lit le même historique NVS en lecture seule et se branchera sur l'API `HalDisplay` dès la fusion de la PR, sans réécrire la mesure. |
| Profil simulateur EEGO A4 (autre fil) | Simulateur 768×552 | Les captures du Lot 4 passeront sur ce profil dès qu'il existera ; d'ici là `simulator` et `metalio-4plus-simulator`. |
| `beta` | Metalio 4 Plus : envs `metalio_eink4plus`, `metalio-4plus-simulator`, `lib/EpdiyMetalio` (LGPL), `densityScaledMetrics()` | Toute interface nouvelle utilise `ORBITINK_UI_PX()` et les métriques du thème pour rester juste à 297 ppi. |
| `tools/metalio-probe` | Outil temporaire d'extraction matérielle | Distinct du Lot 1 ; jamais fusionné. |

`beta` sera fusionnée régulièrement dans `develop/orbitink-next` (merge, jamais de rebase ni de force-push).
Ce fut le cas jusqu'au 13 décembre 2026 : `beta`, l'outil `tools/metalio-probe` et le référentiel R3 sont alors
réconciliés dans `develop` (tags `archive/*`), et la branche `beta` disparaît.

## 2. Architecture actuelle (rappel utile aux lots)

- `src/main.cpp` : démarrage, boucle principale, routage veille/réveil, synchro à la mise en veille.
- `ActivityManager` : pile d'écrans, rendu sur une tâche FreeRTOS dédiée (`RenderLock`).
- Persistance : `SETTINGS` (`/.crosspoint/crossink-settings.json`, écriture atomique + `.bak`), `APP_STATE`, magasins
  `*Store`, fichiers de synchro crash-safe (`src/sync/`, motif `.tmp/.bak`, emplacements CRC).
- BookOrbit : `lib/BookOrbitSync` (client, annotations, signets, file des statistiques),
  `src/activities/reader/bookorbit` (synchro d'un livre), `src/sync` (synchro groupée), catalogue
  `src/activities/browser/bookorbit`, accueil BookOrbit `src/components/themes/bookorbit`.
- Diagnostic existant : anneau RTC des 16 dernières lignes (`lib/Logging`, écran de plantage), export de contexte
  `/crossink-support.json` (`lib/SupportInfo`, liste blanche numérique), journal HTTP de synchro
  `/.crossink/sync.log` (routes en liste blanche, 64 Ko + rotation), journal batterie compilé à la demande
  (`src/util/BatteryDiagnosticLog`, désactivé dans les builds), traces `PERF` du build `eego_a4-debug`,
  écran À propos (RAM, PSRAM, flash, SD, réinitialisation).

## 3. Inventaire de l'existant par lot

Légende : ✅ existe, 🔧 à améliorer, 🆕 nouveau, 🖥️ nécessite une évolution serveur.

### Lot 1 — Diagnostics

| Besoin | État | Base existante |
| --- | --- | --- |
| Journal facultatif sur SD, niveaux, rotation, écritures groupées | 🆕 | `logPrintf()` est le point unique ; aujourd'hui sortie série + anneau RTC seulement |
| Journaux démarrage / système / affichage / VCOM / synchro / performance | 🔧 | Étiquettes d'origine des `LOG_*` ; `sync.log` existe déjà |
| RAM, PSRAM, flash, stockage | ✅ (écran À propos) → 🔧 dans le rapport | `HalDeviceInfo::capture()` |
| État de la calibration VCOM | 🆕 | Historique NVS du SDK (PR #5) ; Metalio : valeur fabricant ou réglage de build |
| Historique démarrages / veilles, batterie | 🔧 | `BatteryDiagnosticLog` (événements Wake/Sleep, mV, %, charge, route de réveil) à activer au runtime |
| État de la synchro BookOrbit | 🔧 | `SyncPending`, `SyncParked`, `sync.log` |
| Benchmarks reproductibles | 🆕 | — |
| Rapport complet + anonymisation | 🔧 | `SupportInfo::Writer` (préférences en liste blanche), `SyncLog` (routes en liste blanche) |

### Lot 2 — BookOrbit Advanced

| Besoin | État | Détail |
| --- | --- | --- |
| Synchro différentielle | ✅ | Flux `GET /api/v1/progress/changes` (curseur par dossier, `SyncState`), file `sync_pending.bin` par livre modifié |
| File persistante, reprise après échec | ✅ | `SyncPending`, `BookOrbitStatsQueue` (2000 événements max), téléchargements catalogue repris (`HttpDownloadResume`) |
| Déduplication, conflits | ✅ | Identifiants de compteurs de stats, `SyncParked` (conflits mis de côté), Smart sync |
| Protection contre la perte de progression | ✅ | `KeptPosition`, écritures atomiques |
| Historique des opérations | 🔧 | `sync.log` existe ; pas de vue sur l'appareil ni dans le rapport → Lot 1 + Lot 2 |
| Smart Offline Library (collections, SmartScopes, étagères) | 🆕 | API disponible (voir §4) ; le catalogue sait déjà lister et télécharger un livre |
| Quotas, politique de conservation | 🆕 | `CardSpace` (comptage rapide exFAT seulement), `BookOrbitDownloadIndex` (livres venus de BookOrbit) |
| Reading Continuity | 🔧 | L'accueil BookOrbit montre les livres lus « sur un autre appareil » ; le téléchargement depuis la tuile existe ; à compléter : ouverture directe à la position distante |
| Cloud Settings | 🖥️ | Aucun endpoint de stockage de paramètres d'appareil (voir §4) |

### Lot 3 — Performance & Power

| Besoin | État | Détail |
| --- | --- | --- |
| Préchargement de pages | 🔧 | `IdleTtfLookahead`, indexation incrémentale (`INDEXING_INCREMENTAL`) |
| Fréquence CPU adaptative | 🔧 | `HalPowerManager::setPowerSaving()` (bascule fixe vers `LOW_POWER_FREQ`) |
| Wi-Fi | 🔧 | `WifiPowerSaveGuard`, puissance d'émission réglable, coupure après synchro |
| Rafraîchissement E-Ink | 🔧 | `REFRESH_FREQ`, `ReaderRefreshScope`, correctif « sunlight fading » |
| Démarrage / réveil | 🔧 | Magasins chargés à la demande ; PR #5 supprime ~9 s de VCOM par réveil |
| Éclairage programmable | ✅ | `FRONTLIGHT_SCHEDULE` (`FrontlightSchedule.h`, `FrontlightTimePickerActivity`) |
| Mode autonomie maximale | 🆕 | Préréglage regroupant des réglages existants |

### Lot 4 — Reading Experience

| Besoin | État | Détail |
| --- | --- | --- |
| Réglages par livre | ✅ | Surcharges par livre (`readerSettingsOverrideMask`), profils TTF |
| Profils de lecture nommés, par série | 🆕 | — |
| Raccourcis et gestes | ✅ | Remappage des boutons, Quick Actions, gestes à deux doigts, appuis longs |
| Minuteur de lecture, veille en fin de chapitre | 🆕 | Seule la veille automatique par inactivité existe |
| Bilan de session | ✅ | Bilan affiché une fois sur l'accueil après la fermeture d'un livre EPUB (lot 4j) |
| Tome suivant | 🔧 | `EndOfBookOptions` + `NextBookFinder` (ordre des fichiers du dossier) ; à enrichir par la série BookOrbit |
| Navigation entre livres en cours | 🔧 | Récents, tuile « autres livres en cours » de l'accueil BookOrbit |

### Lot 5 — Firmware Management

| Besoin | État | Détail |
| --- | --- | --- |
| Canaux OTA | ✅ | Réglage « Canal de mise à jour » : versions stables, versions candidates, manuel (carte SD, aucune requête) — lot 5e |
| Retour à la version précédente | ✅ | Réglages > Système > Version précédente : démarre le firmware de l'autre emplacement OTA après vérification de son image (lot 5c) |
| Sauvegarde / restauration des paramètres | ✅ | Copie datée avant chaque mise à jour, 5 conservées, restauration depuis les réglages (lot 5b) |
| Caches obsolètes | ✅ | `ClearCacheActivity` ; caches des livres retirés détectés et libérés (lot 5d) |
| Nouveautés | ✅ | `ReleaseNotes` propres à OrbitInk, avec masque par appareil (lot 5e) |
| Compatibilité BookOrbit | ✅ | Version et capacités du serveur lues par `plugin/version`, affichées dans les diagnostics (lot 5a) |
| Intégrité des fichiers de synchro | ✅ | Réglages > Système > Diagnostics > Vérifier la synchro, avec réparation sans perte (lot 5f) |

### Lot 6 — OrbitInk Audio (Metalio seulement)

Rien d'existant. Étude seulement tant que l'appareil n'est pas reçu (voir §6).

## 4. Capacités de l'API BookOrbit (serveur v3.12.0, code lu dans `bookorbit/bookorbit`)

Le firmware s'authentifie avec les identifiants de synchro KOReader (`x-auth-user` / `x-auth-key`). Cela ouvre
toutes les routes `/api/v1/koreader/...` protégées par `KoreaderAuthGuard`, et rien d'autre.

| Route (préfixe `/api/v1/koreader`) | Utilisée aujourd'hui | Usage prévu |
| --- | --- | --- |
| `users/auth`, `syncs/progress[/:doc]` | ✅ | — |
| `plugin/catalog/root`, `dashboard[...]`, `sections/:s`, `books`, `books/:id`, `files/:id/download` | ✅ | Lot 2 : listes paginées filtrables par `collectionId`, `smartScopeId`, `seriesId`, `libraryId`, `readStatus` |
| `plugin/catalog/books/query` (POST, `excludeIds`) | non | Lot 2 : différentiel « livres de la collection absents de la carte » |
| `plugin/catalog/manifest` (curseur, `manifestVersion`) | non | Lot 2 : énumération en masse stable pendant un import |
| `plugin/catalog/books/:id/read-status` (PUT) | non | Lot 4 : marquer « terminé » / « à lire » depuis l'appareil |
| `plugin/version` | non | Lot 5 : compatibilité serveur |
| `plugin/page-stats`, `progress`, `annotations/*`, `bookmarks/*`, `book-states`, `match-check` | partiellement | Déjà couverts par la synchro existante |
| `plugin/delivery-settings/:deviceId` | non | Lecture seule possible (variante Read-Aloud) ; pas de stockage libre |

Hors de cette authentification :

- **Livres audio** : `GET /api/v1/audiobooks/:id/manifest`, `GET .../assets/:assetId/content` (requêtes `Range`
  acceptées, donc streaming possible), `GET/PUT .../playback-state` (position en ms, `operationId`,
  `baseRevision`, `manifestRevision` : c'est l'état partagé avec l'appli iOS). Ces routes demandent une session web
  ou une **clé d'API utilisateur** (module `api-key`, routes non réservées aux sessions interactives). Le Lot 6
  demandera donc une clé d'API saisie sur l'appareil, en plus des identifiants KOReader.
- **Préférences du lecteur web** (`/api/v1/reader/preferences/:bookFileId`, `defaults/:formatGroup`) : schéma propre
  au lecteur web ; s'en servir pour l'e-ink serait détourner l'API.

### Besoins côté serveur à documenter (aucun développé ici)

1. **Cloud Settings** : stockage opaque par compte et par appareil (`GET/PUT /koreader/plugin/device-settings/:deviceId`,
   blob JSON versionné avec révision pour les conflits), accessible avec les identifiants KOReader.
2. **Audio avec les identifiants KOReader** (facultatif) : sinon clé d'API dédiée.
3. **Ordre de série exploitable hors ligne** : `seriesIndex` est déjà dans les réponses du catalogue ; rien à
   demander tant que le Lot 4 se limite au tome suivant présent dans le catalogue.

## 5. Budgets mémoire et flash

Mesures du 11 décembre 2026 sur `develop/orbitink-next` (= `beta` 341459200) :

| | EEGO A4 (`eego_a4`) | Metalio 4 Plus (`metalio_eink4plus`) |
| --- | --- | --- |
| Partition app | 6 553 600 o (OTA, 2 emplacements) | 6 553 600 o |
| Image | 6 017 808 o | ≈ 6,06 Mo (92,3 %, doc bêta) |
| Marge | **535 792 o (8,2 %)** | ≈ 492 Ko |
| DRAM statique (.data + .bss) | 128 256 o sur 327 680 | à mesurer au prochain build |
| PSRAM | 8 Mo (framebuffer en PSRAM) | PSRAM octale |

Règle proposée : garder au moins **300 Ko** de marge sur l'A4 pour les intégrations amont et les correctifs.
Budget total des lots 1 à 5 : **≤ 200 Ko** de flash A4.

| Lot | Flash A4 | DRAM statique | Tas / PSRAM à l'exécution |
| --- | --- | --- | --- |
| 1 Diagnostics | ≤ 40 Ko | ≤ 1 Ko | Tampon de journal 16 Ko en PSRAM, alloué seulement si le journal est actif |
| 2 BookOrbit Advanced | ≤ 60 Ko | ≤ 1 Ko | Listes en flux depuis la SD, jamais tenues en entier |
| 3 Performance & Power | ≤ 15 Ko | 0 | Caches dimensionnés selon la PSRAM libre |
| 4 Reading Experience | ≤ 50 Ko | ≤ 1 Ko | — |
| 5 Firmware Management | ≤ 30 Ko | 0 | — |
| 6 Audio | **0 sur l'A4** (code exclu du build) | — | Metalio : décodeur MP3 ≈ 30–40 Ko, AAC/M4B ≈ 60–100 Ko, tampons en PSRAM |

Refonte R3 (fondations et Accueil, 11/12/2026) : +48 880 o, dont 36 138 o pour les deux polices
latines Inter Bold (affichage 19 pt, titres 14 pt) et 1 956 o d'icônes. Image A4 6 209 392 o, marge
**344 208 o**, soit 44 Ko au-dessus du plancher de 300 Ko pour les douze écrans R3 restants
(suivi : `docs/orbitink-next/design/conformite-r3.md`).

Le partitionnement ne change pas : la table actuelle ne peut pas être réécrite par OTA, et la partition `spiffs`
de 3,4 Mo inutilisée ne pourrait être récupérée que par une réinstallation USB. Ce serait une décision du mainteneur,
après étude ; elle n'est pas nécessaire pour les lots 1 à 5.

## 6. Différences matérielles utiles

| | EEGO Reader A4 | Metalio E-Ink 4 Plus |
| --- | --- | --- |
| SoC | ESP32-S3 N16R8, 2×240 MHz | ESP32-S31, RISC-V 2×320 MHz |
| Chaîne | pioarduino 55.03.311 (Arduino 3.3, IDF 5.5) | pioarduino 61.04.00 (Arduino 4.0, IDF 6.1) |
| Écran | UC8279C 768×552, SPI, VCOM mesuré (SDK) | ED047TC2 1216×684, parallèle EPDiy + TPS65185, VCOM dans la puce Bluetooth |
| Stockage | microSD SPI dédiée | microSD SDMMC 4 bits |
| Tactile | GSLX680 | FT6336U |
| Batterie | ADC / estimation | Jauge BQ27220 (I²C 0x55) |
| Audio | aucun | Codec via la puce Bluetooth : ESP32-S31 esclave I²S (BCLK 42, WS 43, DOUT 44, DIN 45), commande UART1 (TX 39 / RX 38, commandes AT), ampli NS4150B, haut-parleur ; firmware fabricant avec minimp3 |
| USB Drive | oui | désactivé (portage USB HS à faire) |

## 7. Risques de régression et parades

| Risque | Parade |
| --- | --- |
| Journal SD qui ralentit ou use la carte | Désactivé par défaut ; tampon PSRAM, écriture groupée depuis la boucle principale seulement, jamais depuis la tâche de rendu ni un callback réseau |
| Interblocage SD (le journal écrit pendant qu'un autre code tient la SD) | Le puits de journal ne fait aucune E/S : il copie dans un tampon protégé par verrou court ; le vidage se fait à un point sûr de la boucle |
| Fuite de données personnelles dans un rapport | Anonymisation à l'écriture et à l'export (URL, adresses IP et MAC, e-mails, identifiants, chemins de livres), routes en liste blanche réutilisées |
| Doublons de statistiques BookOrbit | Ne jamais toucher `crossink-<MAC>`, `.crosspoint/`, le nom d'appareil par défaut, `pluginVersion`, le payload `CrossInk` |
| Suppression automatique d'un fichier personnel (Lot 2) | Ne supprimer que les fichiers inscrits dans `BookOrbitDownloadIndex`, avec option désactivée par défaut et contrôle de taille/hash |
| Conflit avec PR #4 / #5 / profil A4 | Pas de code sous `#if` d'appareils retirés ; accès VCOM en lecture seule ; fusion de `beta` à chaque correctif validé |
| Place flash | Mesure de taille à chaque commit ; audio exclu de l'A4 |

## 8. Évolutions amont pertinentes (veille du 11/12/2026)

À intégrer via `beta`/`main` (pas dans cette branche directement) : SDK 8e9bf29 (VCOM A4, PR #5), mise en page EPUB
après dictionnaire, envois File Transfer, requêtes plugin bornées, tramage BMP, dictionnaire accentué (tous dans
PR #5). À surveiller pour le Lot 3 : rendu d'images accéléré S3 (CrossPoint 7286c8158), file de 4 tours de page
(c584cb67a), passes de gris limitées à la bande (853b12422), réouverture d'EPUB sans réindexation (CrossInk
1b69abbd4). Le Lot 3 ne réécrit pas ces optimisations : il les mesure et les intègre si le gain est confirmé.

## 9. Ordre et contenu des lots

Ordre retenu (dépendances techniques) : **1 → 2 → 3 → 4 → 5**, le Lot 6 restant à l'étude jusqu'à réception de la
Metalio. Le Lot 1 vient en premier parce que ses journaux et benchmarks servent de mesure aux lots 2 et 3.

### Lot 1 — OrbitInk Diagnostics

1. Puits de journal SD (`lib/Diagnostics`) branché dans `logPrintf()` : tampon circulaire en PSRAM, niveaux
   Erreurs / Info (Debug seulement dans un build qui compile les traces Debug), catégorie déduite de l'étiquette
   d'origine (démarrage, système, affichage, VCOM, synchro, performance), vidage groupé (seuil ou 30 s) et avant
   la veille, rotation (taille maximale réglable, 3 fichiers), anonymisation à l'écriture.
2. Journal des démarrages et mises en veille : `BatteryDiagnosticLog` compilé sur les deux cibles et activé au
   runtime par le centre de diagnostic, écrit dans `/.crosspoint/diagnostics/`. Raison de réinitialisation
   ajoutée au journal système.
3. Écran **Paramètres → Système → Diagnostics** : activation, niveau, taille, état (RAM, PSRAM, stockage, VCOM,
   batterie, synchro BookOrbit, derniers démarrages), actions (benchmarks, export, effacement).
4. Benchmarks reproductibles : carte SD (écriture/lecture séquentielle), CPU, mémoire, rafraîchissement d'écran ;
   résultats horodatés dans `bench.csv` avec version et appareil, pour comparer deux firmwares.
5. Rapport complet anonymisé `/.crosspoint/diagnostics/report.txt`, téléchargeable depuis le portail web
   (`GET /api/diagnostics`, `GET /api/diagnostics/report`).
6. Tests natifs (anonymisation, rotation, tampon), captures simulateur, mesures de taille.

### Lot 2 — BookOrbit Advanced

1. Historique des opérations de synchro consultable (sur `sync.log` + résumé des files).
2. Smart Offline Library : sélection de collections / SmartScopes / « À lire », téléchargement des absents lors
   d'une synchro, quota (Mo ou nombre de livres), reprise des téléchargements, politique de conservation
   facultative limitée aux livres téléchargés par OrbitInk et terminés.
3. Reading Continuity : depuis un livre lu ailleurs, télécharger si absent puis ouvrir à la position serveur.
4. Revue du moteur de synchro : scénarios de coupure, files bornées, doublons ; correctifs ciblés seulement.
5. Cloud Settings : spécification de l'endpoint serveur et séparation paramètres communs / propres à
   l'appareil ; export/import local du fichier de paramètres en attendant.

### Lot 3 — Performance & Power

Mesure d'abord (benchmarks du Lot 1, traces `PERF`), puis optimisations ciblées : fréquence CPU par état
(lecture, réseau, veille), coupure Wi-Fi au plus tôt, préchargement adaptatif selon la PSRAM, réduction des
accès SD au réveil, mode autonomie maximale (préréglage). Chaque changement est livré avec sa mesure avant/après.

### Lot 4 — Reading Experience

Profils de lecture nommés (et par série), minuteur de lecture, veille en fin de chapitre, écran de bilan de
session, tome suivant par la série BookOrbit, bascule rapide entre livres en cours, widgets correspondants dans
l'accueil BookOrbit.

### Lot 5 — Firmware Management

Copie versionnée des paramètres avant chaque mise à jour et restauration, retour à la version précédente par
bascule de l'emplacement OTA inactif (après vérification de son en-tête), canal OTA stable / bêta / manuel,
nettoyage des caches orphelins, contrôle d'intégrité des fichiers de synchro, nouveautés par appareil,
vérification de la version du serveur BookOrbit.

### Lot 6 — OrbitInk Audio (étude)

Architecture : module `src/platform/metalio/audio` exclu de l'A4 ; pipeline lecture SD → décodeur (minimp3 pour
MP3 ; AAC-LC pour M4B, choix du décodeur à arbitrer pour la place flash) → I²S esclave vers la puce Bluetooth ;
chapitres M4B (atome `chpl`) et manifeste BookOrbit ; position synchronisée via `playback-state` avec clé d'API.
Faisabilité à démontrer sur l'appareil : horloge I²S fournie par la puce Bluetooth, séquence d'init AT, ampli,
consommation, coexistence avec le rafraîchissement EPDiy et la SD. Tests logiciels possibles dès maintenant :
analyseur de chapitres M4B, client `playback-state`, machine d'états du lecteur.

## 10. Décisions qui reviendront au mainteneur

- Clé d'API BookOrbit sur l'appareil pour l'audio (Lot 6).
- Tout changement de partitionnement (non prévu).
- Fusion de `develop/orbitink-next` dans `beta` puis `main`.

## 11. Après OrbitInk Next : rationalisation des thèmes (perspective, rien d'engagé)

Décision du mainteneur (11/12/2026) : quand l'interface OrbitInk sera aboutie et aura la parité
fonctionnelle avec les thèmes existants, étudier une interface OrbitInk native et
personnalisable, éventuellement avec plusieurs préréglages graphiques reposant sur les mêmes
composants. **Aucune suppression maintenant.**

Mise à jour du 12/12/2026 (plan flash du mainteneur, 09:37Z) : cinq thèmes hérités ont été supprimés
pour libérer de la flash (Lyra 3 Covers, Lyra Carousel, Cover Grid, RoundedRaff, Dashboard).
Classic, Lyra et Minimal restent, car le thème OrbitInk (BookOrbit) en dérive. OrbitInk est le
thème par défaut des nouvelles installations, et un appareil qui utilisait un thème supprimé
passe à OrbitInk. L'écran de veille Dashboard reste disponible. Détail et mesures :
[optimisation-flash.md](optimisation-flash.md).

Mise à jour du 13/12/2026 (décision du mainteneur, option B du nettoyage) : Classic, Lyra et
Minimal ont quitté les réglages (682e541). OrbitInk est le seul thème : le réglage `uiTheme` n'est
plus enregistré et toute valeur lue devient OrbitInk. Le code de ces thèmes reste lié jusqu'à
l'option C de la bêta.3 (section 12) : `LyraTheme`, `MinimalTheme` (il porte aussi le Menu R3
d'OrbitInk, `drawR3Menu`, à déplacer avant toute suppression), `BaseTheme`, les branches
CLASSIC/LYRA/MINIMAL de `UITheme.cpp`, `HomeActivity.cpp` et `ButtonRemapActivity.cpp`, et les
passages du smoke principal qui rendent encore ces thèmes en mémoire.

Préalable, à faire plus tard : un inventaire des thèmes hérités (`src/components/themes/` :
BaseTheme, Lyra, Minimal et les thèmes BookOrbit), avec pour
chacun :

- coût flash (symboles par fichier objet dans le `.map` de `eego_a4`) et RAM ;
- dépendances (polices, icônes générées, réglages, écrans qui testent le thème actif) ;
- fonctions propres (mises en page, widgets, écrans de veille, réglages qui n'existent
  que sous ce thème) et ce qu'il faudrait reprendre dans l'interface OrbitInk avant de
  pouvoir l'enlever ;
- usage réel par le mainteneur.

Puis, thème par thème, décider s'il reste, devient un préréglage de l'interface OrbitInk,
est externalisé ou supprimé, seulement si le gain technique (flash, maintenance, tests)
le justifie. Les réglages déjà enregistrés sur la carte doivent rester lisibles (un thème
retiré retombe sur l'interface OrbitInk).

## 12. Cycle suivant (après la préversion bêta A4 en cours)

Séquence fixée par le mainteneur le 13 décembre 2026 (17:41Z) :

1. finaliser la bêta.2 ;
2. bêta.3, qui ne démarre qu'après la publication de la bêta.2. Contenu arrêté par le
   mainteneur le 13/12 (17:42Z) :
   - migration des données vers `/.orbitink/` (lot S2) ;
   - sécurité TLS : vraie vérification des certificats pour BookOrbit et l'OTA (lot S1) ;
   - séries et continuité de lecture, avec l'étude du code séries de Matcha Reader (lot S3) ;
   - un thème OrbitInk unique, par fusion des anciennes classes (option C du nettoyage, voir section 11) ;
   - les tests encore absents de la CI ;
   - les packs de césure hébergés et signés par OrbitInk, qui ne dépendront plus du site ni de
     la clé de CrossInk BookOrbit (décision du coordinateur du 13/12, 22:11Z ; en bêta.2, cette
     dépendance figure dans les limites connues) ;
   - le chrome OrbitInk (bande d'état, en-têtes, barre de navigation) qui suit le calibrage
     vertical de l'écran : aujourd'hui seules les marges gauche/droite et les coins sont suivis,
     et une marge haute ou basse au-delà d'environ 12 px n'éloigne pas ces bandes du bord
     (décision du coordinateur du 14/12, 03:40Z ; limite connue en bêta.2). Le smoke
     `--screen-calibration` en est le test d'acceptation et entrera alors en CI ;
   - la montée du SDK FreeInk jusqu'à 6143da0 au moins, avec test sur l'A4 : calibration du
     VCOM par médiane de 3 mesures (5fd2c45), noirs maintenus en rafraîchissement rapide
     (cdc110f), rafraîchissement par fenêtre (25c6c6c). Elle retire le patch local
     `patches/freeink-sdk/0003-a4-bounded-busy-wait.patch`, le rétroportage de l'attente BUSY
     bornée de 6143da0 livré en bêta.2 (décision du coordinateur du 14/12, 07:10Z). Fait en
     bêta.3 : SDK épinglé à f588436, patch 0003 retiré, calibration manuelle dans Diagnostics ;
     reste le test sur l'A4 ;
   - un toucher pendant un redessin mis en file d'attente au lieu d'être ignoré (OPDS-1 / UI-1 du
     contrôle) : les écrans qui attendent la fin de leur dessin (`uiReady`) avant d'accepter le
     toucher (catalogue OPDS, panneau d'éclairage, listes d'options, choix d'intervalle) perdent
     aujourd'hui un tap donné pendant un rafraîchissement. Limite connue en bêta.2, à mesurer
     d'abord sur l'A4 au protocole physique ;
   - un contrôle automatique de la zone Retour de l'en-tête OrbitInk (SC2-d-t) : le smoke
     `settings-back` ne décrit que l'en-tête à onglets des thèmes hérités ; le contrat OrbitInk
     arrive avec le travail sur le chrome (meta-rapport-32 de L2) ;
   - les illustrations des livres tramées sur les gris réels de l'A4 (GR-1, meta-rapport-37 de L2) :
     en bêta.2, seules les couvertures, les images de veille et les images ouvertes depuis Fichiers
     suivent les niveaux mesurés du panneau ; les illustrations des EPUB gardent un tramage Bayer à
     4 niveaux réguliers. Alignement sur CrossPoint 326ab3e après mesure d'une page illustrée au
     protocole PP3 ;
   - un balayage commun des caches orphelins (couvertures, images de veille `sleep_<hash>.bmp`,
     caches EPUB de livres disparus) : le cache des images de veille n'est jamais purgé ;
   - les retouches issues des essais physiques de la bêta.2 ;
3. bêta.4 (`2.1.0-beta.4`) : derniers ajouts fonctionnels avant la 2.1.0. Elle sert aussi de référence de
   mesure pour la bêta.5 ;
4. bêta.5 (`2.1.0-beta.5`) : audit intégral, optimisation, fiabilisation et nettoyage du dépôt, avec gel
   fonctionnel (plus aucune fonction nouvelle à partir de la bêta.5) ; voir le
   [plan de la bêta.5](beta5-plan.md) ;
5. RC (`2.1.0-rc.N`) : validation finale et audit indépendant, `develop` gelée ;
6. version stable `2.1.0` sur `main`, seulement avec la validation explicite du mainteneur ;
7. ensuite seulement, une nouvelle phase qui reprend ce que les autres projets suivis
   apportent de positif, intégré et optimisé pour OrbitInk.

Les points 3 à 6 ont été fixés par le mainteneur le 16 décembre 2026. Ils remplacent
l'ancienne étape « optimisation du code, puis version finale 1.0 » : l'optimisation devient
la bêta.5. Numérotation fixée par le mainteneur le 16 décembre 2026 : la première version
stable s'appelle 1.0.0, chaque bêta est une version mineure (bêta.3 = `0.3.0`, bêta.4 =
`0.4.0`, bêta.5 = `0.5.0`) et le dernier chiffre sert aux petits correctifs (`0.3.1`). Le
contenu des bêta.3 et bêta.4 ne change pas. Le 17 décembre 2026, le mainteneur a remplacé cette
numérotation par celle de CrossPoint, sur lequel OrbitInk se base : bêta.3 = `2.1.0-beta.3`,
candidates `2.1.0-rc.N`, version stable `2.1.0`.

Demande du mainteneur du 12/12/2026 (version définitive de 17:34Z). Démarrage seulement après la
livraison de la préversion bêta A4 actuelle **et** la prise en compte de ses retours. Tout
reste sur `develop`, un lot à la fois, avec des commits identifiables et réversibles ;
compilations, tests automatisés, mesures de performance et non-régression après chaque lot.
Les promotions suivent le [cycle de développement](../cycle-de-developpement.md) : bilan
complet, bêtas `X.Y.Z-beta.N` construites depuis `develop` pour les essais physiques du
mainteneur, phase RC sous gel de `develop`, `main` seulement avec sa validation.

### Lot S1 — Sécurité TLS (ex-P7)

- Une seule pile TLS (wolfSSL) pour BookOrbit, OPDS, catalogue, polices, extensions et
  KOReader, avec le paquet complet d'autorités de certification et la vérification de
  l'identité du serveur (aujourd'hui `setInsecure` sur les chemins wolfSSL).
- Erreurs TLS explicites et compréhensibles ; compatibilité avec les serveurs
  auto-hébergés sans jamais désactiver la validation en silence.
- Points contrôlés : chaînes de certificats, noms d'hôtes, certificats expirés ou
  invalides, autorités de certification, fiabilité de la date et de l'heure nécessaires
  aux contrôles, protection des identifiants et jetons, redirections HTTP/HTTPS, erreurs
  de connexion, aucune donnée sensible dans les journaux.
- Mesures : mémoire (interne et PSRAM), taille du firmware (gain attendu ~115 Ko net),
  temps de connexion et de synchro.

### Lot S2 — Migration du stockage vers `/.orbitink/` : bêta.3

Abandonnée le 13 décembre 2026 au matin, puis reprise par le mainteneur le même jour
(17:41Z) : la migration sera le contenu de la bêta.3, une fois la bêta.2 finalisée. Les
données (progressions, statistiques, réglages, identifiants, clippings, files de synchro)
quittent `/.crosspoint/` et `/.crossink/` pour `/.orbitink/`. Exigences avant tout code :

- conception présentée au mainteneur (problème, options, risques, recommandation) ;
- migration par copie vérifiée puis bascule, reprise sûre après une coupure à n'importe
  quelle étape, jamais de suppression des anciens dossiers tant que la copie n'est pas
  confirmée ;
- retour à un firmware antérieur sans perte (les anciens dossiers restent lisibles par
  une version précédente, ou la procédure de retour est documentée et testée) ;
- tests automatisés de la migration (interruptions, carte pleine, données partielles ou
  corrompues) et essais physiques sur l'EEGO A4.

### Lot S3 — Séries et continuité de lecture

- Étude de la gestion des séries de Matcha Reader (code, indexation, métadonnées,
  regroupement, performances, dépendances) ; reprise des seules idées utiles, sans son
  interface ni réorganisation du dépôt.
- Identification : séries BookOrbit en priorité, puis EPUB 3 (collections), puis Calibre ;
  numéro et ordre des tomes (décimaux, manquants, homonymes, éditions différentes,
  métadonnées incomplètes) ; jamais de déduction depuis le seul nom de fichier.
- Bibliothèque : option de regroupement par série compatible liste et grille ; entrée
  unique (nom, couverture, nombre de livres, nombre en local, état de lecture) ; tomes dans
  l'ordre de lecture avec états terminé / en cours / non commencé / seulement sur BookOrbit ;
  téléchargement d'un tome distant depuis la série ; regroupement désactivable ; la
  recherche retrouve toujours un livre par titre, auteur ou série, regroupement actif.
- Continuité : à la fin réelle d'un livre (pas une simple visite de la dernière page),
  écran OrbitInk proposant le tome suivant (ouvrir en local, télécharger puis ouvrir,
  reprendre la progression d'un autre appareil, retour bibliothèque ou série). Jamais de
  livre marqué terminé à tort, de progression écrasée ni de téléchargement automatique ;
  tome introuvable, ordre ambigu ou série finie gérés sans mauvaise proposition ; jamais
  de tome manquant sauté en silence pour proposer un tome ultérieur ; fonctionne aussi
  pour des livres seulement locaux, sans BookOrbit.
- BookOrbit reste la référence ; étude des API réelles (séries, ordre, couvertures, états,
  téléchargement) ; aucun mécanisme concurrent de synchro ou de statistiques ; fonctionne
  hors ligne avec les livres locaux et les métadonnées en cache ; pas de doublon local /
  distant grâce aux identifiants existants.
- Performances A4 et Metalio : pas d'analyse de tous les EPUB à chaque ouverture, index
  incrémental ; mesurer ouverture de la bibliothèque, RAM/PSRAM, taille des index, accès
  microSD, taille du firmware, réactivité, grosse bibliothèque, autonomie ; réserve OTA
  ≥ 300 000 octets sur l'A4.
- Interface : identité R3, icônes, composants, navigation, EN + FR, adaptée aux deux écrans.

Documentation, CHANGELOG, registre de veille et attributions à jour à chaque lot.

## 13. Socle de travail (décisions du 13 décembre 2026)

Le mainteneur a validé l'analyse « organisation Git et regard critique ». Ces points passent
avant toute nouvelle fonction, sans bloquer la bêta.2 :

1. Deux branches permanentes, `develop` et `main` ; phases portées par les tags ; gel de
   `develop` pendant la RC ; procédure de correctif d'urgence écrite
   ([cycle de développement](../cycle-de-developpement.md)). Fait le 13/12.
2. Releases construites par la CI (« Compile Release ») depuis `develop` ou `main`, avec
   binaires, `.sha256` et archive debug du même commit. Fait le 13/12.
3. CI complète : les deux appareils, la suite native et les tests de fumée de synchro
   (CI2, 13/12).
4. OTA multi-appareils : vérifié le 13/12, la liste OTA ignore déjà les releases sans le
   binaire de l'appareil (test natif existant). Reste à surveiller : la liste ne lit que
   les 5 dernières releases ; à élargir seulement si des préversions d'un seul appareil
   s'enchaînent.
5. Recensement des fonctions héritées (extensions, Nearby, OPDS/Calibre, synchro KOReader,
   thèmes historiques, polices SD…) : usage, coût en flash, en code et en tests ; retraits
   seulement après analyse et accord du mainteneur.
6. Mesures de référence sur l'EEGO A4 (build debug) avant toute optimisation : tourne-page,
   démarrage, réveil, consommation, mémoire interne libre.
7. Dette « ESP32-C3 » : les deux cibles ont 8 Mo de PSRAM ; simplifier les mécanismes
   propres au C3 quand la mesure le justifie, sans oublier les limites de la mémoire
   interne (TLS, DMA).
8. Découpage progressif de `EpubReaderActivity.cpp` au fil des lots, jamais en refonte.
9. Documentation allégée (documents de fonctions absentes ou non utilisées) et guide de
   dépôt court pour les sessions de développement (cibles S3/S31 réelles).

