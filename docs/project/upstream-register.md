# Registre de veille OrbitInk

Registre permanent des projets suivis (phase 8 de la [feuille de route](https://github.com/Springwip/OrbitInk/blob/592c741a77fb8aa7218e678c5c8a9267b09cb8d7/docs/orbitink-next/feuille-de-route.md)).
Il garde, pour chaque source, le dernier point analysé et chaque décision : retenu, à
surveiller ou écarté, avec sa raison, le commit d'origine et, une fois porté, le commit
d'intégration dans OrbitInk.

Les relevés hebdomadaires complets (tableaux de conflits) sont tenus hors du dépôt ; ce
registre n'en garde que les décisions. Les commits amont ne sont jamais repris en bloc :
depuis décembre 2026, ils entrent tous en conflit et sont portés à la main. La présence
d'un changement se vérifie dans le code, pas au titre du commit.

**Règle permanente (mainteneur, 15/12/2026)** : chaque mise à jour d'un projet suivi est
comparée à OrbitInk. Ce qui est meilleur que notre code est incorporé, pas seulement
signalé : chaque pick retenu reçoit une version cible (bêta en cours ou suivante) et est
transmis à la production de cette version. Le [gel fonctionnel de la bêta.5](rfc/0002-beta5-quality.md) prévaut : seuls les correctifs et améliorations qui préservent le périmètre validé entrent dans cette bêta ; les fonctions nouvelles attendent le cycle suivant. « À surveiller » ne sert que pour ce qu'on ne
peut pas encore juger (matériel absent, mesure à faire, gros portage à planifier).

Critères de tri : ne retenir que ce qui sert l'EEGO A4, la Metalio E-Ink 4 Plus, le
moteur de lecture, la synchro BookOrbit, la sécurité ou la stabilité, selon l'ordre des
priorités du projet (stabilité, synchro, statistiques, lecture, performance, autonomie,
ergonomie, capacités de chaque liseuse, maintenance).

## 1. Sources suivies et dernier point analysé

| Source | Dépôt, branche | Dernière analyse | Point analysé |
| --- | --- | --- | --- |
| CrossPoint Reader | crosspoint-reader/crosspoint-reader, `develop` (+ branches `perf/*`) | 21/12/2026 | `develop` 68414b1 (21/12) ; relevés `upstream-watch/2026-12-18.md`, `2026-12-20.md` et `2026-12-21.md` (fichiers du projet) |
| CrossPoint Reader, portage Metalio 4 Plus (ajouté 20/12) | crosspoint-reader/crosspoint-reader, `feat-metalio-eink4plus` | 21/12/2026 | 071ca83 (19/12), rien depuis, 84 commits hors `develop` : partitions OTA agrandies, rails d'alimentation gardés 30 s, bords gris en rafraîchissement partiel, mode nuit après reprise rapide ; source de référence du lot Metalio à réception, avec crossink-xray et le SDK amont |
| FreeInk SDK | Free-Ink/freeink-sdk, `main` (+ `feat/metalio-eink4-plus-s31`) | 21/12/2026 | `main` dae6a49 (20/12 : f898065, retours à la ligne dans les textes d'interface ; 3b5b9b6 : T5 S3, PaperS3, IT8951, hors périmètre) ; 564922d (17/12) a fusionné la Metalio 4 Plus ; `feat/metalio-eink4-plus-s31` 9419883 ; OrbitInk épingle dae6a49 + patchs 0004 à 0007 et 0011 |
| CrossInk | uxjulia/CrossInk, `main`, `development`, `release/2.1.0` | 21/12/2026 | v2.1.0-rc-2 (4eefdc6, 17/12), rien depuis ; les 17 rétroportages de 3674323 sont classés |
| CrossInk BookOrbit | agosez/CrossInk-Bookorbit, `main` + branches `release/*` | 21/12/2026 | v2.0.0+bookorbit.2 intégré ; `release/2.0.0-bookorbit.3` jusqu'à 120c037 (07/12), rien depuis |
| Serveur BookOrbit | bookorbit/bookorbit, `main` et releases | 21/12/2026 | **v3.13.0** (16/12) ; `main` f60904b (20/12), rien depuis : lot sécurité et relectures toujours non publiés |
| EchoPoint | hva-org/echopoint | 21/12/2026 | 2.4.0-echo.1, rien depuis le 09/12 (dépôt et SDK hva-org) ; étude phase 6 faite |
| Matcha Reader | eszter007/matcha-reader | 21/12/2026 | **2.1.0** (6f4b047, 16/12) ; `develop` 562edbd (21/12) : environ 80 correctifs de robustesse du lecteur les 20 et 21/12 (relevé `upstream-watch/2026-12-21.md`) |
| Firmware Metalio officiel | CloudZao/Metalio-E-INK4-Plus | 21/12/2026 | v2.0.94 (8c3359f, 19/12) ; source complète MIT depuis v2.0.93 |
| CrossMux (MIT ; seul projet ouvert qui livre l'A4 et la 4 Plus, essayé sur matériel réel) | 0x1abin/crossmux, `main` + branches `codex/metalio-*`, et son SDK 0x1abin/freeink-sdk | 20/12/2026 | c2d4ad1f (09/12), rien depuis ; SDK 240e699 ; analyse `orbitink-next/amont/crossmux-2026-12-17.md` (étude initiale : `orbitink-next/amont/rickyos.md`) |
| RickyOS (veille d'idées, code fermé depuis 1.2 : rien n'est repris) | site RickyOS, r/RickyOS, nouvelles branches du dépôt public | 15/12/2026 | `main` ecfc977e (10/10), branche `codex/metalio-eink4-1.2.11` 016b5138 (15/11), site 1.2 ; relecture mensuelle |
| Doceink (source secondaire : firmware Metalio E-Ink 4 dérivé du firmware officiel, binaires seulement) | Faga250885/Doceink, `main` | 15/12/2026 | 0c2b7f4 (11/12), firmware 0.75.289 ; relecture mensuelle des notes de version ; étude : `orbitink-next/amont/doceink.md` |
| KOReader (référence de lecture, idées seulement : AGPL-3.0) | koreader/koreader, notes de version | 15/12/2026 | Relecture trimestrielle limitée à la mise en page, au module statistiques et à la synchro ; prochaine : mars 2027 |
| Libri (idées et code MIT) | Sadsnake1/libri | 15/12/2026 | Relecture trimestrielle de sa mise en page ; étude : `orbitink-next/amont/libri.md` |
| crossink-xray (proposé 17/12, amont secondaire Metalio) | glaucon1984/crossink-xray, `feat/metalio-eink4plus` + SDK glaucon1984/freeink-sdk `xray/metalio-plus-power-hold` | 20/12/2026 | 6ede630 (17/12, tag eink4plus.22), rien depuis ; analyse `orbitink-next/amont/crossink-xray.md` |
| EPDiy, ESP-IDF, Arduino-ESP32, pioarduino | — | 21/12/2026 | EPDiy 2.1.3 ; ESP-IDF **v5.5.7** (15/12, branche de l'A4) et v6.2-beta1 ; Arduino-ESP32 4.0.0 ; pioarduino 55.03.313 / 61.04.00 (OrbitInk : 55.03.311 pour l'A4, 61.04.00 pour la 4 Plus) ; aucun avis de sécurité |

## 1 bis. Veille d'idées et sources ignorées (17/12/2026)

| Source | Statut | Dernier point | Raison |
| --- | --- | --- | --- |
| Kaft (maxvoltar/kaft-crosspoint, MIT) | Veille mensuelle d'idées | 1.1.0 2fea890 (18/12) | Interface et performance 4 Plus ; base CrossPoint plus ancienne que la nôtre |
| Monoleaf (dochoithuvi/Monoleaf, GPL-3.0) | Veille mensuelle d'idées, jamais de code | v1.5.4 88fbc0c (20/12) | Base CloudZao ; qualification et mesures 4 Plus ; idées 20/12 : tramage 16 gris, réduction d'image par moyenne de zone |
| CrossPink (binaires ttakashinn/crosspink-releases) | Ignoré, guides d'installation une fois par trimestre | 9.12.21 (16/12) | Source non publiée, pas d'A4 |
| Inx Pro (obijuankenobiii/inx-pro, MIT) | Ignoré | 690c575 (03/12) | Ni A4 ni 4 Plus, plus de lien avec l'amont |
| DuoReader (duoreader.pages.dev) | Ignoré | 2.0.7 | ROM fermée, TTS et assistant IA hors périmètre |

## 2. Retenus

| Source | Commit d'origine | Changement | Cible | Intégration OrbitInk |
| --- | --- | --- | --- | --- |
| FreeInk SDK | 8e9bf29 | VCOM de l'A4 mesuré à la demande, plus d'attente de ~9 s au réveil | A4 | Épinglé sur toutes les branches |
| FreeInk SDK | 96590be, 86852d5, ebbd3f5 (montée à 9582f66) | Forme d'onde des gris de l'A4 (gris foncé distinct du noir), API `imageGrayLevels()`, passe noire après nettoyage | A4 | Intégré sur develop pour 0.1.0-beta.2 (validé en simulateur et par les tests du pilote ; pas encore sur l'A4) |
| CrossPoint | 326ab3e | Tramage des images calé sur les gris réels de la dalle | les deux | Adapté sur develop pour 0.1.0-beta.2 (profil Even d'OrbitInk : seuils aux milieux des gris mesurés, étiquette `_lv…` dans les noms de cache) |
| CrossInk BookOrbit | 3cfc62c (branche release/2.0.0-bookorbit.3) | Fenêtre de 52 semaines de l'accueil BookOrbit gardée dans ses données quand l'horloge revient en 2000 (#146 amont) | les deux | Porté sur develop pour 0.1.0-beta.2 ; develop n'écrivait plus hors limites depuis 6ef90be, la bêta.1 plantait (vérifié sous ASan) ; test BookOrbitHomeReadingDataTest |
| CrossInk BookOrbit | 07747d1 | Minutes quotidiennes vidées quand l'horloge revient en 2000 | les deux | Porté sur develop pour 0.1.0-beta.2 ; test AClockResetTo2000StartsOver |
| Doceink | `installer/device_ops.py`, notes 0.75.189 / 0.75.235 / 0.75.255-263 / 0.75.259 | Sauvegarde 4 Plus plus sûre (double lecture comparée, MAC dans le nom, vérification après restauration) ; contrôles à réception (RAM interne pendant le Wi-Fi, module Bluetooth du VCOM, reprise de charge) | 4 Plus | Documentation, develop pour 0.1.0-beta.3 (`docs/metalio-4plus/`) |
| CrossMux (MIT) | doc `metalio-eink4-plus.md`, champ `wifiMaxTxPower` | 4 Plus : SD en 1 bit à 20 MHz, Wi-Fi b/g/n sans économie modem à 15 dBm max, plafond du rétroéclairage, table des partitions écrite en dernier, pas de veille légère sur S31 | 4 Plus | develop pour 0.1.0-beta.3 (liste n° 27), rien ne change sur l'A4 |
| RickyOS (idée seulement) | notes 1.2.11 | Nouvel essai de démarrage de la carte si le premier accès I²C échoue (réimplémenté, aucun code repris) | 4 Plus | develop pour 0.1.0-beta.3 (liste n° 27) |
| CrossInk dev | acf0cc092 | Mise en page EPUB conservée après une recherche au dictionnaire | les deux | À porter |
| CrossInk dev | bd824ecfe | Envois du transfert de fichiers plus fiables | les deux | À porter |
| CrossInk dev | ff0c6d84b | Requêtes réseau des plugins bornées avant la veille | les deux | À porter (préféré à CrossPoint f97dfce70) |
| CrossPoint | 1285f49b9 | Tramage réinitialisé quand un BMP est relu | les deux | À porter |
| CrossPoint | 10b96e6f8 | Dictionnaire : mots accentués, grecs, cyrilliques en majuscule | les deux | À porter |
| CrossPoint | #4150 (patch SdFat `0003-sync-fat-before-data-cache`, `develop` 342a3a1) | SdFat écrit la FAT avant le répertoire : une coupure pendant une écriture ne peut plus faire partager les mêmes données à deux fichiers | les deux | Porté en 0.1.0-beta.2. Manqué par le relevé du 12/12 (signalé par l'étude EchoPoint/Matcha) |
| Matcha Reader | 419e92b1 (lecture SD dans l'analyseur EPUB) | Une erreur de lecture SD (-1) n'est plus prise pour une longueur énorme : l'analyseur EPUB (chapitre, aperçu, police du corps) et la lecture TXT la traitent comme une erreur | les deux | Porté en 0.1.0-beta.2, avec trois tests natifs |
| FreeInk SDK | 6143da0 | Attente BUSY bornée sur l'A4 (BUSY flottant sur certaines unités) | A4 | Rétroporté : patch SDK 0003 (f91a92f7, 14/12), retiré en bêta.3 avec la montée à f588436 (741f88d) |
| CrossInk dev | 6c92c78 | Espaces insécables à largeur fixe dans la justification (guillemets et ponctuation française) | les deux | Porté sur develop pour 0.1.0-beta.3 (1c4b46f), identité de mise en page changée pour les seules pages justifiées |
| Matcha | cbea474c | Bus I2C de la Metalio à 100 kHz (la jauge BQ27220 bloquait le bus 2 s) | Metalio | Porté sur develop pour 0.1.0-beta.3 dans le patch SDK 0002 (1860f8d) ; à valider en premier sur la 4 Plus |
| Matcha | 3c763deb, 7632743b, 90dac4dc, f131e6f9, 3ef5a3db, da00a1cc | 100 % seulement en fin de livre, livre fini synchronisé comme fini (dernier chapitre d'une page, chapitre final vide) | les deux | Défaut reproduit au simulateur (78,9 % envoyés pour un livre fini). Porté sur develop pour 0.1.0-beta.3 (d596d8f) : dernière page envoyée comme fin du livre, 100 % affiché seulement sur la dernière page. Cas du chapitre final vide (3ef5a3db) non couvert |
| FreeInk SDK | 5fd2c45, f588436, cdc110f, 25c6c6c, 0e50c8a, 9969055 (montée à f588436) | A4 : VCOM = médiane de 3 mesures sauvegardées, historique NVS sûr en cas de coupure, sonde CW2015 réessayée, noirs inchangés tenus en rapide, rafraîchissement par fenêtre | A4 | Intégré sur develop pour 0.1.0-beta.3 (741f88d) : pin à f588436, patch 0003 retiré, Diagnostics lit l'historique VCOM du SDK |
| CrossPoint 2.1 | 5edeac3 | Calibration manuelle de l'écran de l'A4 (3 mesures, médiane) | A4 | Porté sur develop pour 0.1.0-beta.3 (741f88d) : action « Calibrer l'écran (VCOM) » de Diagnostics |
| CrossPoint 2.1 | 36bd50d (équivalent OrbitInk) | Tampons de lien mis à zéro : plus d'octets de tas non initialisés dans les caches de section | les deux | Porté sur develop pour 0.1.0-beta.3 (0a127ed), sans changer la version du cache |
| CrossPoint 2.1 | b32f907 | Jeton de plugin conservé si l'écriture échoue | les deux | Déjà couvert : le jeton passe par une écriture en fichier temporaire puis renommage (`FilePublication`) |
| CrossPoint 2.1 | a6be7fd (partie Range) | Téléchargement de plugin : corps entier repris si le serveur ignore `Range` | les deux | Porté sur develop pour 0.1.0-beta.3 (6707bf7), test du smoke plugin (4a80b24) |
| crossink-xray | 246a4a2 (`FONT_PROGRESS_REDRAW_MS`) | Image de progression au plus toutes les 2 s pendant les téléchargements (polices, OTA, packs) | les deux | Porté sur develop pour 0.1.0-beta.3 (`src/util/ProgressFramePacer.h` : polices, OTA, packs) |
| crossink-xray, CrossPink, CrossMux | — (documentation) | Limite deux doigts du FT6336U ; nouvelle table de partitions = installation USB complète, jamais OTA | Metalio | Porté sur develop pour 0.1.0-beta.3 (`docs/metalio-4plus/`) |
| CrossMux (MIT) | 1378b600 (`HalOtaSlot.cpp`, `BootActivity.cpp:34`) | Nouvelle version confirmée seulement après un démarrage réussi, sinon retour seul à l'ancienne | les deux | **0.1.0-beta.3** (liste n° 30) : étude faite, le chargeur Arduino a le retour arrière ; choix du mainteneur attendu (retour automatique seulement vers une image qui connaît `/.orbitink/`) |
| KOReader (idée, AGPL) | `statistics.koplugin/main.lua:29-30` | Temps par page borné : moins de 5 s = page sautée, plus de 120 s = 120 s | les deux | Intégré sur develop pour 0.1.0-beta.3 (67e8dfa, 74cb0f1 ; n° 24 J2), règle réécrite, aucun code repris |
| Matcha (MIT) | 9fb64776 | Polices d'éditeur protégées selon IDPF (EPUB 3) | les deux | Porté sur develop pour 0.1.0-beta.3 (6c33bf4, n° 32) |
| CrossPoint | 0305aaa (#3891, fenêtre 15/10 → 01/11) | Veuves et orphelines, titre gardé avec le texte qui suit | les deux | Lot moteur (bêta suivant la bêta.3), version du cache des sections à monter |
| CrossPoint | 8cf400c (#4110) | Dictionnaire : toutes les définitions d'un homographe | les deux | Lot moteur, avec le lot dictionnaire de CrossPoint 2.1 |
| Libri (MIT), idée Plato / crengine | `engine/layout/TotalFit.kt`, `docs/TYPESETTING.md` | Justification optimale avec césure, pénalité de lignes césurées consécutives, espaces compressibles, ponctuation suspendue | les deux | Lot moteur, après mesure du temps de mise en page d'un chapitre sur l'A4 ; étude `orbitink-next/amont/libri.md` |
| CrossPoint | cc1cfd5, ed708b3, 6f31fc1 (branche `perf/psram-page-lookahead`) | Deux pages suivantes déjà dessinées en PSRAM | les deux | 0.1.0-beta.4 (optimisation), à mesurer avec la trace détaillée |
| CrossPoint | f446f5e (#4734) | Couvertures PNG sans somme Adler-32 | les deux | 0.1.0-beta.4 |
| Diptyx (idée) | — | Veille légère entre deux pages | A4 | 0.1.0-beta.4, mesure d'abord ; interdite sur la 4 Plus (PSRAM) |
| Kaft | `loadChapterMarks` (branche theme) | Barre de progression du livre découpée par chapitres | les deux | Après la v1 (fonctionnalité ; la bêta.4 est réservée à la RFC-0001) |
| Kaft | audit performance n° 8 | Index de bibliothèque en PSRAM | les deux | B5-03 si un finding de performance le justifie, mesuré avant/après |
| crossink-xray | d08df9b, 02158ac, 877fa1e | Pré-rendu de la page suivante en PSRAM (530 → 50 ms mesurés), méthode `Turn ms` | les deux (préparation pilote : Metalio) | Après la v1 (changement d'architecture), avec le correctif xray 6ede630 |
| Monoleaf (idée, GPL) | a2ff8dd | Garde-fou de performance natif contre le tag précédent | les deux | B5-01, outillage de mesure (idée seulement) |
| Matcha (MIT) | 0cb19714, f35a6fea | Dictionnaires installés par Wi-Fi depuis un catalogue | les deux | Après la v1, avec le catalogue signé d'OrbitInk |
| CrossMux (MIT) | 34327c7e | Zones tactiles du lecteur réglables (grille 3 × 3, coins, appui long) | les deux | Après la v1 |
| CrossPoint 2.1 | 0528c2f, 522b4f0, 4b6fdec, f7e5e65, 92e8714, 1f64131, 5b0c7c6 | Moteur : text-transform, ponctuation après tiret cadratin, pas de césure des titres, TOC sans tirets conditionnels, encadrés grisés, crénage en double | les deux | Bêta suivant la bêta.3, groupé avec un changement de version du cache |
| CrossPoint 2.1 | aaf50e4, 86bde44, 19a36ed, 7050511, dd86a5e, a317833 (+ 10b96e6) | Dictionnaire : mot resélectionné, liens, boutons latéraux, balayage, interligne, noms longs | les deux | Bêta suivant la bêta.3 |
| FreeInk SDK | 564922d (#262, 42c8cb9, 7e06fa0, 54e6408) | Metalio 4 Plus native dans le SDK amont ; tampon d'ombre asynchrone en PSRAM | les deux | Intégré avec la montée à dae6a49 (après la bêta.6) : le SDK remplace nos patchs 0001 et 0002 et `lib/EpdiyMetalio` ; 0004 conservé. SD en 4 bits et I2C à 400 kHz comme le SDK, à contrôler à réception. Le tampon d'ombre n'a pas d'effet sur l'A4 (`HalDisplay.cpp`, `displayBufferAsyncNoShadow`) |
| CrossPoint, CrossInk | 665c2ec, e0f8fa1 (db892fb, 1f29c19) | Première connexion Wi-Fi automatique avec 15 s ; scan refusé redemandé | les deux | **B5-03** (`WifiSelectionActivity.cpp:904`, `:412`) |
| Kaft (MIT) | 3b1d53a | wolfSSL en PSRAM : TLS ne prive plus la radio de mémoire interne | les deux | **B5-03**, mesuré sur l'A4 ; Metalio avant son premier test réel |
| CrossInk | 3674323 (f1a4da8, 8e6ef5c) | Validation des dictionnaires différée au réveil ; police de secours à la demande | les deux | **B5-03**, mesuré (`main.cpp:1955`, `:1706`) |
| CrossInk | 4eefdc6 | Liste Recents lue avec bornes et arrêt sur enregistrement tronqué | les deux | **B5-02** finding intégrité (`RecentBooksStore.cpp:230-266`) |
| CrossInk | 3674323 (3fa0b19) | USB Drive de l'A4 : déconnexion manuelle d'une session bloquée | A4 | **B5-02** si reproduit ; ajoute un bouton, accord de Joel requis |
| CrossInk | 3674323 (af6cf64) | Le tiroir Éclairage ne se rouvre plus après une synchro lancée depuis l'Accueil | les deux | **B5-02** finding de parcours : même code chez nous pour KOReader et BookOrbit (`Activity.cpp:59-65`, `setPendingOverlayResume`) |
| CrossInk | 3674323 (86197ff) | « Chargement » affiché quand l'ouverture d'un EPUB déjà en cache est lente | les deux | **B5-03**, si la mesure d'ouverture de la bêta.5 montre un écran figé (absent : pas de `showCachedEpubLoading` dans `BookLoadingFeedback`) |
| CrossInk | 3674323 (83c1b22) | Délai de grâce avant de repasser le processeur en basse fréquence entre deux étapes (`deferPowerSaving`) | les deux | **B5-03**, mesuré (absent de `HalPowerManager`) ; utile seulement si l'indexation montre des allers-retours de fréquence |
| CrossInk | 3674323 (691f1b5) | OPDS : un lien de recherche dans une entrée n'est plus pris pour le lien de la section | les deux | **B5-02** finding mineur, 2 lignes (`OpdsParser.cpp:269`, même défaut) |
| CrossInk | 3674323 (04462fb) | L'en-tête d'une note de bas de page ramène à la lecture au tactile | Metalio | **B5-02**, à traiter avec le lot tactile de la 4 Plus (absent : pas de `handleFootnoteBackTap`) |
| CrossInk | 3674323 (556ce60) | Ordre des boutons − / + de l'espacement des caractères en paysage | A4 | **B5-02** finding mineur d'interface, à vérifier sur l'A4 en paysage (absent : pas de `frontSliderIncreaseButton`) |
| CrossPoint | 5532bb7 (#4860) | Raccourcis du bouton d'alimentation inertes derrière le menu de fin de livre | les deux | **Bêta.5, P0/P2 selon la feuille de route** (relevé 20/12) : défaut reproduit au simulateur sur develop ce77f1a (un signet posé derrière le menu par un raccourci). Correctif proposé : coupure, recherche de mot, notes et signet inertes derrière le menu, quel que soit le bouton ; en attente de la feuille de route validée |
| CrossPoint | 7afd544 (#4471) | « My Clippings.txt » et « crash_report.txt » hors de la bibliothèque, de la grille et des suggestions | les deux | Bibliothèque et Récents déjà couverts (6cf2979, `FsHelpers::isFirmwareWrittenFile`). Suggestions de fin de livre : défaut reproduit au simulateur sur develop ce77f1a (`NextBookFinder.cpp` propose « My Clippings.txt » après un livre à la racine) ; correctif proposé pour la bêta.5, en attente de la feuille de route validée |
| CrossPoint | ff7c756 (#4887) | Notes de bas de page : un lien vers un identifiant porté par un `<span>` (absent de la table des ancres) est résolu à la demande dans le HTML du chapitre | les deux | **B5-02** finding lecture : même défaut chez nous (`ChapterHtmlSlimParser.cpp:258` et `:2460` écartent les `span`, `EpubReaderActivity.cpp:6270` et `:6466` n'ont pas de repli) ; `getPageForVisibleTextOffset` existe déjà (`Section.h:243`) |
| CrossPoint | 1ecda60 (#4518) | A4 : la page suivante est préparée en PSRAM pendant que la dalle joue le tour de page | A4 | **B5-03**, mesuré sur l'A4 (absent : pas de `PagePrerender`, `HalDisplay::displayGrayBuffer` sans travail d'attente) ; le pilote A4 du SDK f588436 suffit |
| Matcha Reader | 4b26288 | Tables de classes de crénage hors de la pile (1,7 Ko remplacés par deux champs de bits de 64 octets) | les deux | **B5-02** finding mémoire : même code chez nous (`SdCardFont.cpp:561` et `:578`, environ 1,5 Ko sur la pile) |
| Matcha Reader | 55c0bfa | Toute lecture de page se fait sous le verrou de rendu (une lecture pendant une mise en page rendait une page abîmée) | les deux | **B5-02** finding de concurrence, à vérifier : deux lectures sans verrou chez nous (`EpubReaderActivity.cpp:3294`, `ClipSelectionActivity.cpp:575`), les autres sont verrouillées |
| Matcha Reader | 7a23663, fb244d7, 122d1c3, 2681c31 | Une erreur de lecture de la carte ou un manque de mémoire pendant la mise en page n'efface plus le HTML ni les pages déjà en cache | les deux | **B5-02** finding de robustesse, à vérifier par injection d'erreurs SD (OrbitInk a son propre arrêt pour mémoire basse, `Section.cpp:756-812`, `:1024-1149`) |

## 3. À étudier ou à surveiller

| Source | Commit | Sujet | Raison |
| --- | --- | --- | --- |
| Matcha | b83a972f | Sessions mises en attente après une perte d'horloge, recalées au premier NTP | À étudier avec la dérive d'horloge relevée sur l'alpha.1 ; vérifier licence et provenance avant tout portage |
| Matcha | a2948697, 3e5e89b9, 65ceac9b | Espaces des appels de note, joints invisibles, renommage sans écraser un autre cache | Utiles au moteur ; changement de version de cache à évaluer |
| CrossInk dev | 02276222, 7f29ad51, 2eeb2b6d, 8bc6544, 21aa754, a306e5b, bc78230 | Vitesse de lecture cumulée et affichée | Temps restant plus juste, gros portage ; à reprendre à la sortie de CrossInk 2.1.0 |
| CrossInk dev | 5ac43a1, 1191207, 4ac16c0 | Ornements et lettrines, chapitres découpés indexés sur PSRAM, progression sans charger l'EPUB | Lecture et performance ; avec les picks CrossPoint 2.1 de même nature |
| CrossInk dev | 2a1d32f8, 02d28a22, 1b69abbd4 | Ouverture d'EPUB allégée sur PSRAM, réouverture sans réindexation | L'A4 et la 4 Plus ont de la PSRAM |
| CrossInk dev | 30773b890, e4a4ec0f2, d67a0b8c1, 79dc9078a, 8d46f4617, 8adcb91f3 | Mise en page, crénage, police par défaut, mode sombre programmé | Lecture et ergonomie, conflits moyens |
| CrossPoint | 7286c8158, c584cb67a, 853b12422, 59ac4d9fe | Rendu d'images S3, file de tours de page, passes de gris | Performance (couvertures PNG f446f5e retenues pour la bêta.4) |
| CrossPoint | 66873570c | Ligne d'état de l'A4 en paysage | À vérifier sur l'appareil (OrbitInk a son propre `panelLayout`) |
| CrossPoint | 522b4f0de, 0528c2f7a, bd663a135, c62f24c56 | Coupure après tiret cadratin, text-transform, petites capitales, pavé « Aller à % » | Gros portages |
| CrossPoint | fcb990c, 64de38b0a, ac4b53b | Réveil tactile GT911, appui central tactile coupé, veille 16 gris | Metalio : à revoir quand la 4 Plus sera là |
| FreeInk SDK | 63b438f | VCOM de la 4 Plus via TPS65185 | Metalio, branche non fusionnée |
| Firmware Metalio | v2.0.89, v2.0.90 | Bus I2C partagé, audio, BLE | Metalio |
| CrossPoint | fenêtre 15/10 → 01/11/2026 | Commits jamais relus par une étude (0305aaa y était passé inaperçu) | À relire une fois, puis marquer « analysée » ici |
| CrossPoint | e652cc247 + e204e68 (2.1) | Clé de cache EPUB chemin + taille + date, anciens caches renommés | Pas avant la fin de la migration `/.orbitink/` : renommage de dossier par livre sans journal (risque de coupure, plan de migration § 10) ; à rouvrir après la v1 avec `lib/StorageMigration` |
| CrossPoint 2.1 | 51e0baa | Mémoire libérée après un échec de police TTF | Vérifier d'abord si OrbitInk fuit dans ce cas sur l'A4 |
| CrossPoint 2.1 | 6e7caa2, b9c2347 | A4 : pleine gamme de gris pour les pages avec images, contrôleur au repos après 500 ms | Partiels chez nous ; à juger sur l'A4 |
| CrossPoint 2.1 | d227038, fc8f605, 1a9fdc1, fb72db9, 4c36e7c, 3331d18, 31e1329 | Rendu avec PSRAM, progression sans charger l'EPUB, poignées réutilisées, veille plus rapide, rafraîchissement par fenêtre des barres | Performance et autonomie : à mesurer sur l'A4, 31e1329 après la montée du SDK |
| CrossInk BookOrbit | 120c037 | Livre lu sur un autre appareil marqué terminé | Rejoint le pick « statut fini/abandonné » validé pour la première bêta après la v1 |
| Serveur BookOrbit | 000ee3a (non publié) | KOSync : horodatage cohérent, « le plus récent gagne » en base | À la prochaine version du serveur, vérifier que les envois d'OrbitInk portent un horodatage frais |
| crossink-xray | `HalPanelVcom` (eink4plus) | VCOM d'usine lu dans la puce Bluetooth, réglage VCOM | Metalio à réception |
| crossink-xray | `FREEINK_EPDIY_POWER_HOLD_MS=0`, réveil TPS 4 ms | Mise sous tension de la dalle 4 Plus | Mesure à réception |
| crossink-xray | 467f22b, 314f4d8 | Haptique, touches réglables 4 Plus | Après la v1 / lot Metalio |
| Kaft | performance-audit.md | Attentes et flashs de la 4 Plus, chaleur auto de l'éclairage, graisse du texte | Lot Metalio / après la v1 |
| Inx Pro | 891eddf | Plancher TLS calculé sur le tas interne réel | Mesurer la consommation wolfSSL en bêta.4 |
| Monoleaf (idée) | f188059 | Lectures conservées après déplacement d'un livre par USB | Avec la clé de cache e652cc2, après `/.orbitink/` |
| Serveur BookOrbit | v3.13.0 (000ee3a, b3fc81b) | « Le plus récent gagne » selon l'heure serveur ; sessions des lectures finies | Compatible à la lecture du code ; lancer la suite d'intégration contre v3.13.0 en B5-04 avant la mise à jour du serveur de Joel |
| CrossInk | 3674323 (f5468565) | Cause d'un échec de synchro affichée | Interface : après la v1 |
| Firmware Metalio | v2.0.93 (MIT) | Source officielle : charge, SOC, VCOM TPS65185, partitions | Référence du lot Metalio à réception ; confirme le plafond d'éclairage à 10 % déjà dans notre patch 0002 |
| Matcha | 580959e | Calendrier des statistiques compact | Idée d'interface, après la v1 |
| Serveur BookOrbit | f60904b (`main`, non publié) | Une relecture ne s'ouvre qu'après une session de 5 min commencée à 5 % au plus ; un ancien signet rejoué ne recrée plus de lecture | « Relire » d'OrbitInk : la 2e lecture n'apparaîtra côté serveur qu'après 5 min de lecture. Suite d'intégration contre la version qui le publie (B5-04) |
| Serveur BookOrbit | 08cb767, 18c7653, c2b62e4, 7c409c6, 0c57183 (`main`, non publiés) | Lot sécurité (requêtes sortantes, archives, portée des clés, OIDC, image Node) | Mettre à jour le serveur dès la version publiée, après la suite d'intégration |
| CrossPoint | 53d6f89, 5b97986 | Code et chaînes retirés par carte | Idée de gain de flash : B5-03, mesuré sur l'A4 |
| CrossPoint | 5454800 | Balayage de bord pour l'éclairage et sa chaleur | 4 Plus (tactile) : après la v1 |
| CrossPoint `feat-metalio-eink4plus` | 880c5ac, 8b4929c | Verrou de rendu à la fermeture de la barre d'outils ; échelle d'interface par tâche | Vérifier en B5-02 si le défaut existe chez nous |
| FreeInk SDK | f898065 | Retours à la ligne respectés dans les textes d'interface dessinés via `GfxRendererTarget` | Arrive avec la montée du SDK (B5-04) ; OrbitInk utilise cette cible (`TextSelectionOverlay.cpp`, `ReaderSliderHints.h`) |
| ESP-IDF | v5.5.7 (15/12) ; d1097d583 (`master`) | Version corrective de la branche de l'A4 ; mémoire RSA de l'ESP32-S31 alimentée avant les calculs | B5-04 : à prendre quand pioarduino publiera une plateforme 55.x sur v5.5.7 ; d1097d583 à suivre pour le TLS de la 4 Plus |
| Matcha Reader | 2de9b59, 353159b, 5c0bf8c | GIF entrelacés dessinés avec la PSRAM ; balises en majuscules ; numérotation après une liste masquée | Lecture : à vérifier sur un corpus de livres en B5-02 avant de décider |

## 4. Écartés

| Source | Commit | Sujet | Raison |
| --- | --- | --- | --- |
| CrossPoint | 63f1df6 | Appui long pour réveiller | Déjà le cas sur l'A4 (400 ms) |
| CrossPoint | 83e76c766 | Reprise depuis les XPointers KOReader | Déjà présent (`lib/EpubPosition/KOReaderXPath.h`) |
| CrossPoint | 4880923ba | Horloge du lecteur envoyée avec les sessions | Couvert : sessions horodatées en UTC, sessions futures retenues |
| CrossInk dev | aa9d43525 | Retour à `/.crosspoint` | OrbitInk n'a jamais migré ; la migration `/.orbitink/` est un lot à part |
| Serveur BookOrbit | v3.12.0, 3181d193, 1cdf39a9 | Progression tardive d'une app, tri des séries | Côté serveur ; aucun endpoint appelé par OrbitInk n'a changé |
| CrossPoint 2.1 | 589522e, fd4dbe4 | Synchro au coucher et signets vers un serveur KOSync générique, authentification Basic des extraits | OrbitInk a sa propre synchro BookOrbit |
| CrossPoint 2.1 | 9d76fc7, 6c18b7a, a6be7fd (TLS) | Identifiants bloqués en WebDAV, fragments TLS de 2 Ko, réservation des enregistrements | Déjà présents (`WebDAVHandler.cpp:965`, `HAVE_MAX_FRAGMENT`, `reserveFullRecord`) |
| CrossPoint 2.1 | — | Vérification des certificats TLS, patchs SdFat au-delà de 0003 | Absents de la 2.1 (`setInsecure()` partout, patchs 0001 à 0003 identiques aux nôtres) : rien à reprendre pour la bêta.3 n° 2 et n° 19 |
| Matcha | 66f3267e, 544621fe, 3cff01d5 | Livre récent enregistré avant libération, liste de bibliothèque, file de tours pendant la mise en page | Structures absentes d'OrbitInk (`rememberBookOnceRendered`, `library_cache.json`, file de tours) |
| CrossPoint 2.1 | 22ac5b7 | UTF-8 invalide remplacé par U+FFFD en conversion TXT/Markdown | Sans objet : OrbitInk n'a pas cette conversion, et son lecteur TXT remplace déjà les octets invalides (`utf8NextCodepoint`) |
| CrossMux | 1378b600 (partie polices) | Polices de la carte copiées dans le slot OTA inactif | Ce slot garde la version précédente (« Version précédente » et retour automatique) |
| CrossPoint | 472021c (`FlashBlobCache`) | Cache de polices de mise en forme en flash | Écritures indiennes, hors périmètre |
| LightPoint | — | Passage d'Arduino à ESP-IDF pur | Gros chantier sans gain de lecture ; le SDK FreeInk reste sur Arduino |
| CPR-vCodex, CrossMux | `ReadingStats*`, `Achievements*` | Statistiques retouchées sur la liseuse, succès, séries de jours | BookOrbit reste la seule source des statistiques |
| CrossPoint | 7532ddd (`fix/session-clock-rtc`) | Heure de l'appareil envoyée avec les sessions | Propre au serveur CrossPoint ; OrbitInk se recale déjà sur la puce RTC (`TrustedTime.h`) |
| InkPoint X, AvesO3, Marginalia OS, EchoPoint, KOReader, Readest, Foliate | — | FB2/PDF, AO3, magasin d'applications, jeux, Bluetooth HID, vocabulaire, traduction, TTS | Hors vocation ou hors périmètre |
| Divers | — | Xteink, ESP32-C3, Picco, Sticky, X4 Pro, Waveshare, OPDS, CJK vertical, manga, lettrine | Hors périmètre matériel ou fonctionnel |
| CrossPoint | 57c17e4, 36156d4, 1946892, ebccd99 | 100 % en fin de livre, notes au tactile, veille pendant le tour auto, OTA dev vers finale | Déjà présents (d596d8fe/037b8562 ; `EpubReaderFootnoteSelectActivity.cpp:62` ; `EpubReaderActivity.h:760` ; `FirmwareVersion.cpp`) |
| CrossPoint, Matcha, CrossInk | b22ca4a, e57387a, 9ce8cbe, f33d463 | Lettrines, clés de langue par carte, calibration VCOM A4 | Pas de lettrines ni de packs SD chez nous ; calibration déjà sous Diagnostics |
| CrossInk | 3674323 (a5e6c29, 73db4ad) | Préparation des livres récents pendant la charge, couvertures de veille en gris pendant l'indexation | Pas d'indexation en charge chez nous (pas de `ChargingBookPreparation`) |
| CrossInk | 3674323 (b20f465, f5e3736) | Plugin Hub sur liseuses à peu de mémoire ; tiroir du lecteur X4 Pro | Hors périmètre (C3, X4 Pro) |
| CrossInk | 3674323 (bcda91c) | Chiffre 8 redressé dans la petite police d'interface (Inter 8 pt) | Notre `inter_8_regular.h` est régénéré par la chaîne de la bêta.4 et diffère déjà de l'amont ; à regarder dans la RFC-0001 seulement si le 8 paraît penché sur l'A4 |
| Matcha | de759df | Session de livre comptée seulement après une page tournée ou 1 min | Déjà plus strict chez nous : une session compte à partir de 60 s de lecture active (`ReadingSessionStats.cpp:33`, test `ReadingSessionCheckpointTest`) |
| Matcha | ef8b8f4 | Réponse KOSync vide `{}` lue comme 0 % | Synchro KOReader générique seulement ; à revoir si un serveur KOSync tiers est utilisé |
| FreeInk SDK, firmware Metalio officiel, Kaft | 3b5b9b6, v2.0.94, 1.1.0 | Autres liseuses ; assistant de premier démarrage ; en-tête de bibliothèque | Rien pour l'A4 ni la 4 Plus |
| Matcha Reader | ef7ae18, e43da0c, 952769b, c3bc6ef, 84ee6ee | Espacement des caractères ajouté une fois, allocations sans redémarrage, image de veille envoyée par WebSocket, polices gardées après un envoi coupé | Déjà couverts ou structure absente : espacement passé à chaque mesure (`ParsedText.cpp:275-387`), allocations `nothrow` (`ChapterHtmlSlimParser.cpp:656`, `:1386`), pas de `sleepImageChanged` ni de `FontUpload` chez nous |
| CrossPoint | 68414b1 (#4891) | Titre de la barre d'état qui chevauche l'horloge | Notre barre d'état n'utilise pas ce code (`titleMarginLeftAdjusted` absent) |

## Mise à jour

À chaque relevé : avancer la colonne « Point analysé », ajouter les nouvelles décisions,
et renseigner le commit d'intégration quand un changement est porté. Un portage cite son
commit d'origine et sa licence dans son message de commit.

Avant tout import : vérifier la révision exacte de la source, la fonction déjà présente chez
nous, les dépendances, la mémoire, la liseuse visée, les tests et la licence. Garder
l'attribution d'origine et noter ici pourquoi le changement est retenu ou écarté. La licence MIT
d'un dépôt ne couvre pas forcément toutes ses dépendances ni le firmware assemblé.

Le relevé couvre aussi les dépendances que CrossPoint patche (`scripts/sdfat_patches/`,
`scripts/patch_*.py`) et les correctifs de stabilité des forks suivis (Matcha Reader,
EchoPoint) : le correctif SdFat #4150 a été manqué parce que seul le code applicatif était
relu.

Le 15/12/2026, une comparaison élargie à 19 forks et 6 logiciels de lecture
(`orbitink-next/amont/ameliorations-projets-suivis.md`) n'a trouvé aucun autre projet à
suivre régulièrement : les autres visent les Xteink, sont arrêtés ou en retard sur OrbitInk.
Ses retenus et ses écartés sont reportés plus haut.

Le 17/12/2026, une étude de sept autres projets (`orbitink-next/amont/synthese-sept-projets-2026-12-17.md`)
a proposé crossink-xray comme amont secondaire pour la Metalio et mis Kaft et Monoleaf en veille
d'idées (section 1 bis) ; ses retenus sont reportés plus haut.

Le 20/12/2026, le relevé `upstream-watch/2026-12-20.md` a ajouté la branche Metalio de
CrossPoint (`feat-metalio-eink4plus`) aux sources suivies et reporté ici les décisions du
18/12, jusque-là seulement dans la copie du registre tenue dans les fichiers du projet.
