# Registre de veille OrbitInk

Registre permanent des projets suivis (phase 8 de la [feuille de route](feuille-de-route.md)).
Il garde, pour chaque source, le dernier point analysé et chaque décision : retenu, à
surveiller ou écarté, avec sa raison, le commit d'origine et, une fois porté, le commit
d'intégration dans OrbitInk.

Les relevés hebdomadaires complets (tableaux de conflits) sont tenus hors du dépôt ; ce
registre n'en garde que les décisions. Les commits amont ne sont jamais repris en bloc :
depuis décembre 2026, ils entrent tous en conflit et sont portés à la main. La présence
d'un changement se vérifie dans le code, pas au titre du commit.

Critères de tri : ne retenir que ce qui sert l'EEGO A4, la Metalio E-Ink 4 Plus, le
moteur de lecture, la synchro BookOrbit, la sécurité ou la stabilité, selon l'ordre des
priorités du projet (stabilité, synchro, statistiques, lecture, performance, autonomie,
ergonomie, capacités de chaque liseuse, maintenance).

## 1. Sources suivies et dernier point analysé

| Source | Dépôt, branche | Dernière analyse | Point analysé |
| --- | --- | --- | --- |
| CrossPoint Reader | crosspoint-reader/crosspoint-reader, `develop` (+ branche `feat-metalio-eink4plus`) | 12/12/2026 | jusqu'à 326ab3e, 63f1df6, fcb990c (11/12), ac4b53b (12/12) |
| FreeInk SDK | Free-Ink/freeink-sdk, `main` (+ `feat/metalio-eink4-plus-s31`) | 12/12/2026 | jusqu'à 9582f66 ; OrbitInk épingle 9582f66 depuis la bêta.2 |
| CrossInk | uxjulia/CrossInk, `main` et `development` | 12/12/2026 | `main` à v2.0.0 ; `development` jusqu'aux commits du 11/12 (2a1d32f8, 02d28a22) |
| CrossInk BookOrbit | agosez/CrossInk-Bookorbit, `main` | 12/12/2026 | v2.0.0+bookorbit.2 (01/12), entièrement intégré |
| Serveur BookOrbit | bookorbit/bookorbit, `main` et releases | 12/12/2026 | v3.12.0 ; `main` jusqu'à 1cdf39a9 |
| EchoPoint | hva-org/echopoint | 12/12/2026 | 2.4.0-echo.1 (09/12) ; étude approfondie prévue (phase 6) |
| Matcha Reader | eszter007/matcha-reader | 12/12/2026 | jusqu'à b83a972f, 3e5e89b9, a2948697, 65ceac9b (12/12) ; étude approfondie prévue (phase 6) |
| Firmware Metalio officiel | CloudZao/Metalio-E-INK4-Plus | 12/12/2026 | v2.0.90 (11/12) |
| EPDiy, ESP-IDF, Arduino-ESP32, pioarduino | — | 12/12/2026 | EPDiy inchangé depuis août ; ESP-IDF v6.2-beta1 ; Arduino-ESP32 3.3.13 / 4.0.0 ; pioarduino 55.03.313 |

## 2. Retenus

| Source | Commit d'origine | Changement | Cible | Intégration OrbitInk |
| --- | --- | --- | --- | --- |
| FreeInk SDK | 8e9bf29 | VCOM de l'A4 mesuré à la demande, plus d'attente de ~9 s au réveil | A4 | Épinglé sur toutes les branches |
| FreeInk SDK | 96590be, 86852d5, ebbd3f5 (montée à 9582f66) | Forme d'onde des gris de l'A4 (gris foncé distinct du noir), API `imageGrayLevels()`, passe noire après nettoyage | A4 | Intégré sur develop pour 0.1.0-beta.2 (validé en simulateur et par les tests du pilote ; pas encore sur l'A4) |
| CrossPoint | 326ab3e | Tramage des images calé sur les gris réels de la dalle | les deux | Adapté sur develop pour 0.1.0-beta.2 (profil Even d'OrbitInk : seuils aux milieux des gris mesurés, étiquette `_lv…` dans les noms de cache) |
| CrossInk BookOrbit | 3cfc62c (branche release/2.0.0-bookorbit.3) | Fenêtre de 52 semaines de l'accueil BookOrbit gardée dans ses données quand l'horloge revient en 2000 (#146 amont) | les deux | Porté sur develop pour 0.1.0-beta.2 ; develop n'écrivait plus hors limites depuis 6ef90be, la bêta.1 plantait (vérifié sous ASan) ; test BookOrbitHomeReadingDataTest |
| CrossInk BookOrbit | 07747d1 | Minutes quotidiennes vidées quand l'horloge revient en 2000 | les deux | Porté sur develop pour 0.1.0-beta.2 ; test AClockResetTo2000StartsOver |
| CrossInk dev | acf0cc092 | Mise en page EPUB conservée après une recherche au dictionnaire | les deux | À porter |
| CrossInk dev | bd824ecfe | Envois du transfert de fichiers plus fiables | les deux | À porter |
| CrossInk dev | ff0c6d84b | Requêtes réseau des plugins bornées avant la veille | les deux | À porter (préféré à CrossPoint f97dfce70) |
| CrossPoint | 1285f49b9 | Tramage réinitialisé quand un BMP est relu | les deux | À porter |
| CrossPoint | 10b96e6f8 | Dictionnaire : mots accentués, grecs, cyrilliques en majuscule | les deux | À porter |
| CrossPoint | #4150 (patch SdFat `0003-sync-fat-before-data-cache`, `develop` 342a3a1) | SdFat écrit la FAT avant le répertoire : une coupure pendant une écriture ne peut plus faire partager les mêmes données à deux fichiers | les deux | Porté en 0.1.0-beta.2. Manqué par le relevé du 12/12 (signalé par l'étude EchoPoint/Matcha) |
| Matcha Reader | 419e92b1 (lecture SD dans l'analyseur EPUB) | Une erreur de lecture SD (-1) n'est plus prise pour une longueur énorme : l'analyseur EPUB (chapitre, aperçu, police du corps) et la lecture TXT la traitent comme une erreur | les deux | Porté en 0.1.0-beta.2, avec trois tests natifs |

## 3. À étudier ou à surveiller

| Source | Commit | Sujet | Raison |
| --- | --- | --- | --- |
| Matcha | b83a972f | Sessions mises en attente après une perte d'horloge, recalées au premier NTP | À étudier avec la dérive d'horloge relevée sur l'alpha.1 ; vérifier licence et provenance avant tout portage |
| Matcha | a2948697, 3e5e89b9, 65ceac9b | Espaces des appels de note, joints invisibles, renommage sans écraser un autre cache | Utiles au moteur ; changement de version de cache à évaluer |
| CrossInk dev | 02276222, 7f29ad51, 2eeb2b6d | Vitesse de lecture cumulée entre sessions | Temps restant plus juste, gros portage |
| CrossInk dev | 2a1d32f8, 02d28a22, 1b69abbd4 | Ouverture d'EPUB allégée sur PSRAM, réouverture sans réindexation | L'A4 et la 4 Plus ont de la PSRAM |
| CrossInk dev | 30773b890, e4a4ec0f2, d67a0b8c1, 79dc9078a, 8d46f4617, 8adcb91f3 | Mise en page, crénage, police par défaut, mode sombre programmé | Lecture et ergonomie, conflits moyens |
| CrossPoint | 7286c8158, c584cb67a, 853b12422, f446f5ee2, 59ac4d9fe | Rendu d'images S3, file de tours de page, passes de gris, couvertures PNG | Performance |
| CrossPoint | 66873570c | Ligne d'état de l'A4 en paysage | À vérifier sur l'appareil (OrbitInk a son propre `panelLayout`) |
| CrossPoint | 522b4f0de, 0528c2f7a, bd663a135, c62f24c56 | Coupure après tiret cadratin, text-transform, petites capitales, pavé « Aller à % » | Gros portages |
| CrossPoint | fcb990c, 64de38b0a, ac4b53b | Réveil tactile GT911, appui central tactile coupé, veille 16 gris | Metalio : à revoir quand la 4 Plus sera là |
| FreeInk SDK | 63b438f | VCOM de la 4 Plus via TPS65185 | Metalio, branche non fusionnée |
| Firmware Metalio | v2.0.89, v2.0.90 | Bus I2C partagé, audio, BLE | Metalio |
| CrossPoint | e652cc247 | Clé de cache EPUB chemin + taille + date | Invaliderait tous les caches ; OrbitInk a déjà une clé stable |

## 4. Écartés

| Source | Commit | Sujet | Raison |
| --- | --- | --- | --- |
| CrossPoint | 63f1df6 | Appui long pour réveiller | Déjà le cas sur l'A4 (400 ms) |
| CrossPoint | 83e76c766 | Reprise depuis les XPointers KOReader | Déjà présent (`lib/EpubPosition/KOReaderXPath.h`) |
| CrossPoint | 4880923ba | Horloge du lecteur envoyée avec les sessions | Couvert : sessions horodatées en UTC, sessions futures retenues |
| CrossInk dev | aa9d43525 | Retour à `/.crosspoint` | OrbitInk n'a jamais migré ; la migration `/.orbitink/` est un lot à part |
| Serveur BookOrbit | v3.12.0, 3181d193, 1cdf39a9 | Progression tardive d'une app, tri des séries | Côté serveur ; aucun endpoint appelé par OrbitInk n'a changé |
| Divers | — | Xteink, ESP32-C3, Picco, Sticky, X4 Pro, Waveshare, OPDS, CJK vertical, manga, lettrine | Hors périmètre matériel ou fonctionnel |

## Mise à jour

À chaque relevé : avancer la colonne « Point analysé », ajouter les nouvelles décisions,
et renseigner le commit d'intégration quand un changement est porté. Un portage cite son
commit d'origine et sa licence dans son message de commit.

Le relevé couvre aussi les dépendances que CrossPoint patche (`scripts/sdfat_patches/`,
`scripts/patch_*.py`) et les correctifs de stabilité des forks suivis (Matcha Reader,
EchoPoint) : le correctif SdFat #4150 a été manqué parce que seul le code applicatif était
relu.
