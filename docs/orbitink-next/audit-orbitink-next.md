# Audit de la branche develop/orbitink-next (12 décembre 2026)

Phase 2 du plan du mainteneur (11/12, 23:18Z), après la fin de R3 (`0d12c61`). Base comparée :
`beta` (`1c00300`). La branche apporte 110 commits et touche 569 fichiers
(+28 133 / −10 190 lignes).

Tous les résultats ci-dessous viennent de compilations et de tests réels, sur le
simulateur ou sur l'hôte Linux. **Aucune validation physique** n'a été faite : chaque
document de lot liste ce qui doit être vérifié sur l'appareil.

## 1. Méthode

- Les contrôles de la CI ont été rejoués à la main, car la CI ne tourne que sur `main` et
  les pull requests :
  - formatage `clang-format` 21 ;
  - analyse statique `cppcheck` (`pio check -e eego_a4`, défauts bas, moyens et hauts) ;
  - contrats de publication A4 (`test_eego_a4_release.py`, `test_build_identity.py`) ;
  - contrôles et tests des traductions ;
  - suite `language_cache` compilée seule.
- Suite native CTest complète, test de fumée du simulateur sur les profils A4 et Metalio,
  scénarios d'intégration BookOrbit (serveur réel en conteneur), scripts de test hors
  CTest.
- Revue du diff contre `beta` : marqueurs oubliés (TODO, FIXME, `printf` de débogage),
  allocations qui peuvent avorter. Rien de nouveau trouvé : les activités sont créées
  avec `std::make_unique`, comme dans le reste du code.
- Mesures flash et RAM sur chaque appareil (`firmware.bin` A4, ligne « Flash: » Metalio).

## 2. Optimisations faites pendant l'audit

| Étape | Commits | A4 | Metalio |
| --- | --- | --- | --- |
| P9 : un seul moteur printf et un seul moteur scanf | `55b2bca`, `e1b86fe` | −32 800 o | −26 888 o |
| P10 : langues d'interface lues depuis la SD retirées (EN et FR intégrés) | `860d2ea`, `8919bad` | −46 928 o, RAM −2 984 o | −46 620 o, RAM −2 992 o |

Les détails, les mesures et les vérifications sur l'appareil sont dans
[optimisation-flash.md](optimisation-flash.md).

Réserve OTA (emplacement de 6 553 600 o) :
- **A4 : 1 050 480 o.** L'objectif d'1 Mio est atteint.
- **Metalio : 1 019 682 o.** Il manque 28 894 o, attendus du lot TLS (S1) du cycle suivant.

RAM statique : A4 126 392 o, Metalio 131 364 o.

## 3. Anomalies trouvées et corrigées

| Anomalie | Origine | Correction |
| --- | --- | --- |
| `test_web_rename_state.py` plantait (`IndexError`) | **Régression de cette branche** : le retrait de XTC (`4a5c8f5`) a supprimé deux cas, ce qui a décalé les indices des cas refusés | Cas nommés (`CACHE_CONFLICT`, `BAD_CLIPPINGS`, `RECENT_FAILURE`) avec contrôle de leur identité (`70a2c95`) |
| Même script : trois attentes périmées | Évolutions héritées de CrossInk : le renommage réécrit les extraits au format v7 ; l'entrée récente d'un EPUB pointe vers le modèle de vignette ; l'état est enregistré de façon atomique, donc un lien symbolique cassé ne provoque plus d'échec | Format v7 attendu, avec ses champs par défaut ; modèle de vignette attendu ; échec d'écriture provoqué par `state.json.tmp`. Les 20 contrôles passent, dont la récupération partielle (erreur 500 et données conservées) |
| `test_reader_settings_transitions.py` ne compilait plus | **Branche** : le résumé de session (`083e43a`) et les minutes par jour de l'écran Statistiques R3 ajoutent deux appels dans `commitReadingStatsSession` | Bouchons et vérifications : chaque session validée est comptée une fois dans les deux (`70a2c95`) |
| Scripts qui lançaient `.pio/build/simulator/program` | **Branche** : l'environnement simulateur X4 a été supprimé (`84851d4`) | Chemin `eego-a4-simulator` par défaut |
| Scénario d'intégration `catalog_sort_filter` en échec | **Branche** : le lot 2a (`8b85cd6`) a inséré la ligne « Télécharger les manquants » dans le menu de tri, si bien que deux appuis HAUT tombaient sur « Vue liste » et que l'ordre n'était jamais inversé | Trois appuis HAUT (`90266f7`). Le firmware était correct |
| Formatage refusé par la CI (8 fichiers) | Branche : en-têtes d'icônes et de logo générés, `main.cpp`, clavier R3 | `clang-format` appliqué (espaces et retours à la ligne seulement, plus un `#include` déplacé). Le pilote epdiy vendu (LGPL, `lib/EpdiyMetalio`) est exclu du formatage, comme les autres bibliothèques tierces (`b3a6fab`) |
| `AssetDownloadTest` avorté (cas de collision des paquets de traduction) | **Branche** : P10 (`860d2ea`) retire l'installateur de langues SD par défaut ; le test, qui couvre ce téléchargement, ne le compilait plus | Le test compile l'installateur (`ORBITINK_SD_UI_LANGUAGES=1`), comme `date_formatting` (`111eda7`). Aucune attente changée |
| Captures du simulateur rognées de 2 px par bord (548 × 764 et 680 × 1212) | Paquet simulateur hérité : rognage qui imite un cadre de liseuse Xteink | Rognage à 0 pour les deux profils OrbitInk (`-DSIMULATOR_BEZEL_INSET_PX=0`). Les vrais cadres sont déjà les `viewableInsets` du profil matériel. README corrigé |

Les scripts `test_reader_restart_stats.py` et `test_reader_stats_latency.py`, signalés
cassés avant l'audit, passent depuis les corrections natives du 12/12 (`a1e6e26`).

Le scénario `home_also_reading_link` passe depuis `1c6f6d9`.

`test_web_rename_content_keyed.py` passe sans modification ; seul son chemin par défaut
a changé.

## 4. Contrôles sans défaut

- `cppcheck` sur l'A4 : aucun défaut (bas, moyen ou haut).
- Traductions : anglais et français complets et cohérents. `test_check_translations`,
  `test_i18n` et `test_language_asset_publication` passent. `test_web_i18n` passe pour
  le portail.
- Suite `language_cache` compilée seule, comme dans la CI : 13 sur 13.
- Contrats de publication A4 et identité de build : OK.

## 5. Points connus, non corrigés dans ce cycle

| Point | Pourquoi | Suite |
| --- | --- | --- |
| Synchro BookOrbit, OPDS, catalogue, polices, plugins et KOReader Sync n'authentifient pas le serveur (wolfSSL `setInsecure`) | Changement de sécurité qui demande sa propre validation | Lot S1 TLS du cycle suivant |
| Données internes dans `/.crosspoint/` et `/.crossink/` | Migration réversible à concevoir | Lot S2 `/.orbitink/` (bêta.3) |
| Réserve OTA Metalio sous 1 Mio (1 019 682 o) | Seul P7 (une seule pile TLS) apporte assez sans retirer de fonctionnalité | Lot S1 |
| Le commit `1ea3771` (mécanisme du portail bilingue) ne compile pas seul : `fr.json` arrive au commit suivant | Pas de réécriture d'historique (pas de force-push) | Sans effet sur le résultat final ; signalé pour un éventuel `git bisect` |
| Le test de fumée `--asset-downloads` pilote encore un paquet de langue allemand | Le téléchargement de langues est coupé dans OrbitInk ; ce test manuel est documenté comme tel | À reprendre seulement si le téléchargement de langues revient |
| Fragmentation de la PSRAM | Le simulateur n'a pas de vraie PSRAM | Protocole dans optimisation-flash.md, à faire sur l'appareil |
| L'écran de démarrage ne peut pas être capturé dans le simulateur | Il disparaît avant la première capture | Vérification sur l'appareil |
| Les captures antérieures au 12/12 n'ont pas leurs 2 px de bord | Prises avec le rognage du simulateur | Refaites au fil des prochaines galeries |

## 6. Retours du premier test de l'alpha.1 sur l'EEGO A4 (12/12, soir)

Le mainteneur a flashé `0.1.0-alpha.1` (`f834efc`) à 20:47Z. Tactile réactif, lecture correcte.
Corrections faites sur `develop/orbitink-next` pour la bêta.1 :

| N° | Retour | Correction | Commit |
| --- | --- | --- | --- |
| 1 | Barre de navigation de la Bibliothèque inactive | L'écran enregistrait 6 actions pour 4 places (`FreeInkApp<32,4>`) : capacité portée à 6, et `scripts/test_ui_handler_capacity.py` contrôle les 36 écrans dans la CI | `09758f4` |
| 2 | Icône de téléchargement sur des livres déjà présents | Coche « sur la liseuse » dans Récemment ajoutés | `e194154` |
| 3, 5, 9 | Interface incohérente, heure et batterie de tailles différentes, menu rapide hérité | Une seule bande d'état, en-têtes et lignes R3 partout, menu rapide R3 | `5ad87ae`, `c1f325e` |
| 4 | Icône Wi-Fi inutile sur l'A4 | Retirée sur l'A4 (gardée sur la Metalio) | `5ad87ae` |
| 7 | Revenir au menu de lecture d'origine | Panneau R3 désactivé, onglets d'origine | `50a821c` |
| 8 | Réglages depuis le menu rapide sans barre du bas | Barre affichée | `0543806` |
| 10 | Télécharger tous les livres manquants | Action dans l'en-tête de la page BookOrbit | `6db6ba8` |
| 13 | Horloge en avance (−171 s en 357 s) | Non corrigé : le démarrage journalise maintenant l'heure système et celle de la puce RTC pour trouver la source qui avance | `4619224` |
| 14 | `power.csv` : redémarrages « Other », veilles manquantes | Redémarrages du firmware nommés, veille notée avant la synchro de veille | `4619224` |
| 16 | Bitter proposée sans son pack | Masquée tant que `/fonts/Bitter/` est absent (sauf si déjà choisie) | `ebcfa18` |
| 17 | Écran Mises à jour (version tronquée, « Vérifier le slot », canal) | Version complète, ligne retirée, canaux Stable / Bêta / Alpha / Manuel avec aide, texte du retour arrière réécrit | `db64492` |
| 18 | Heure de synchro en UTC, « Hors ligne » permanent, série de 2 jours sans lecture | Heure locale, plus d'état hors ligne sur l'A4, un jour de série demande une minute de lecture | `5faf207`, `b9cf2ff` |
| 19 | Nouveautés proposant des packs de langue | Un seul bouton OK | `e7b74ac` |
| — | Cohérence globale (priorité du mainteneur) | Dialogues, listes d'options, boutons, Menu, Statistiques, libellés complets ; inventaire dans `inventaire-coherence-ecrans.md` (fichiers du projet) | `da65bbe` à `2c19b0d` |

Reportés à la bêta.2 (choix du mainteneur) : tuiles du catalogue (11) et vraies couvertures
dans Récemment ajoutés (12). À surveiller sur l'appareil : réindexation après
redémarrage (6), dérive de l'horloge (13).

## 7. Validation technique avant la bêta.1 (12/12/2026, `111eda7` puis `6b2bbe3`)

| Contrôle | Résultat |
| --- | --- |
| Firmware EEGO A4 (`eego_a4`) | Compilé : 5 509 408 o, réserve OTA 1 044 192 o, RAM statique 126 440 o |
| Firmware Metalio (`metalio_eink4plus`) | Compilé : 5 540 892 o, réserve OTA 1 012 708 o, RAM statique 131 420 o |
| Test de fumée, profil A4 | Réussi |
| Test de fumée, profil Metalio | Réussi |
| Suite native CTest | 2 634 sur 2 634, après réparation de `AssetDownloadTest` (section 3) |
| Scénarios d'intégration BookOrbit | 54 sur 54. Deux scénarios de l'Accueil supposaient que la première touche du clavier tape « 1 » ; le clavier R3 range les chiffres sous ?123, donc elle tape « q ». Leurs noms attendus suivent la touche, et le cas « nom déjà pris » est gardé |
| Traductions, capacité des écrans | OK (36 écrans) |

Aucun test n'a été supprimé, désactivé ni assoupli. Rien de tout cela n'est une
validation physique.
