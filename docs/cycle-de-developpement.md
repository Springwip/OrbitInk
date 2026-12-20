# Cycle de développement, branches et releases d'OrbitInk

Document de référence, permanent. Défini par le mainteneur le 12 décembre 2026, puis
réorganisé par lui le 13 décembre 2026 : deux branches permanentes, les phases de maturité
portées par les tags et les releases. Numérotation des versions revue par le mainteneur le
16 décembre 2026 à 14:14 UTC : « La 1.0.0 devrait être la version finale, chaque bêta doit
avoir un numéro x.y.z […] (donc bêta 2 devrait être 0.2.0) et le z devrait être pour des tout
petits correctifs » (sections 4, 5 et 8), puis remplacée par lui le 17 décembre 2026 à
01:38 UTC : « Vu que OrbitInk se base sur crosspoint, il est logique de reprendre la
numérotation des builds » ; le cycle en cours est aligné sur CrossPoint 2.1.0. Il s'applique à toutes les sessions de développement,
présentes et futures. En cas de conflit avec un autre document du dépôt, celui-ci prévaut ;
seule une nouvelle décision du mainteneur peut le modifier. Le 20 décembre 2026, le
mainteneur a supprimé `main` : `develop` est la seule branche permanente
([ADR-0007](project/adr/0007-single-branch.md)).

## 1. Branche permanente

| Branche | Rôle | Releases construites depuis la branche |
| --- | --- | --- |
| `develop` | Tout le développement : fonctions, corrections, optimisations, travaux graphiques, documentation, audits, reprises de projets externes, versions de test physique. Branche par défaut du dépôt. | `vX.Y.Z-beta.N` (bêtas), `vX.Y.Z-rc.N` (candidates) : préversions ; `vX.Y.Z` (stable), sur le code de la candidate validée |

- La branche `gh-pages` n'est pas une branche de développement : elle publie les paquets de
  césure signés (section 8).
- **Aucune nouvelle branche sans l'autorisation explicite du mainteneur.** Le travail est
  organisé en commits, lots, tickets et tags. Une règle GitHub interdit la création de
  branches à tout autre que le mainteneur.
- Les anciennes branches `beta`, `develop/orbitink-next`, `design/orbitink-interface`,
  `docs/orbitink-vision-roadmap` et `tools/metalio-probe` ont été réconciliées dans `develop`
  le 13 décembre 2026 ; `main` a été supprimée le 20 décembre 2026. Leurs têtes sont
  conservées par les tags `archive/*` (section 8).

## 2. Ce qui revient au mainteneur

Le travail technique est conduit en autonomie. Sont réservés au mainteneur :

1. La validation des essais physiques d'une bêta (condition pour passer en phase RC).
2. La validation finale de la version candidate.
3. L'autorisation de construire la version stable.
4. La publication d'une release (préversion ou stable).
5. La création de toute nouvelle branche.

Une validation intermédiaire n'autorise jamais l'étape suivante. Des tests automatisés
réussis ne valent jamais validation physique, et une compilation réussie ou un essai sur
simulateur n'est jamais présenté comme tel.

## 3. Alpha — `vX.Y.Z-alpha.N` depuis `develop`

- Lots traités séparément, commits identifiables, cohérents et réversibles.
- Après chaque lot : compilations des deux appareils, tests automatisés, contrôles de
  performance (flash, réserve OTA, RAM, PSRAM, temps), non-régression, captures des
  simulateurs étiquetées comme telles. La CI de `develop` doit être verte.
- Une alpha est une préversion, jamais présentée comme stable.

## 4. Bêta — `vX.Y.Z-beta.N` depuis `develop`, pour les essais physiques

- Après validation technique complète et **bilan complet** (contenu, commits, mesures,
  tests, écarts, limites, points à valider sur appareil), une bêta est construite depuis
  `develop`. Le tag fige exactement ce que le mainteneur teste ; le développement continue
  sur `develop` pendant ses essais.
- Chaque bêta contient : firmware de chaque appareil concerné, commit Git exact, empreintes
  SHA-256, changelog, limites connues, résultats des tests automatisés, instructions
  d'installation et de récupération, protocole d'essais physiques, ELF et carte de liaison.
- Le mainteneur réalise les essais réels : stabilité, réactivité, autonomie, ergonomie,
  mémoire, synchro BookOrbit, nouvelles fonctions, migration des données, comportement
  après redémarrage.
- Une correction est faite sur `develop`, testée, puis publiée dans la bêta suivante
  (`beta.N+1`). Cette bêta contient aussi le travail fusionné entre-temps : le bilan de
  chaque bêta liste tout ce qui a changé depuis la précédente.
- Passage en RC seulement après validation explicite de la phase bêta.

## 5. Release Candidate — `vX.Y.Z-rc.N` depuis `develop`, sous gel

- **À partir de `rc.1`, `develop` est gelée** : seules des corrections y entrent, jusqu'à la
  version finale ou l'abandon de la RC. Les fonctions prêtes attendent le cycle suivant.
- Audit approfondi de **tout** le firmware candidat : qualité et cohérence du code, erreurs,
  régressions, fuites et dépassements mémoire, RAM/PSRAM, réserve flash, ressources,
  performances, sécurité TLS et réseau, protection des données et identifiants, fiabilité
  du stockage, résistance aux interruptions, gestion d'erreurs, récupération, synchro
  BookOrbit, exactitude des statistiques, dépendances, licences et attributions,
  composants inutiles, exclusions matérielles par firmware, CI/CD, documentation.
- Campagne complète : tests automatisés, non-régression, simulateurs. Jamais de test
  supprimé, désactivé ou assoupli pour réussir. Une correction qui change un comportement
  validé sur appareil exige de nouveaux essais physiques.
- Rapport final détaillé, puis attente de la validation finale du mainteneur.

## 6. Finale — `vX.Y.Z` depuis `develop`

- Après autorisation : construction de `vX.Y.Z` depuis `develop`, sur le commit portant la
  RC validée ou sur un commit ultérieur qui ne change que des fichiers Markdown (notes de
  version, changelog, README). Le code est identique à la RC ; seules diffèrent la version
  inscrite et, si nécessaire, la documentation. `release.yml` le vérifie et refuse sinon.
- Dernières vérifications (compilation, tests, intégrité), puis publication après
  autorisation explicite.

## 7. Correctif d'urgence d'une version stable

Cas rare. Avant la première version stable, préférer le retour à la version précédente (Réglages, slot OTA
précédent) suivi d'une RC normale depuis `develop`. Si un correctif stable est
indispensable alors que `develop` contient du travail non validé : avec l'autorisation du
mainteneur, branche temporaire `hotfix/X.Y.Z` depuis le tag stable, correctif,
`vX.Y.(Z+1)-rc.1` et `vX.Y.(Z+1)` construites depuis cette branche, validation, fusion dans
`develop`, suppression de la branche.

## 8. Tags, releases et traçabilité

- Versionnement sémantique ; un tag par version, commun aux deux liseuses. Numérotation
  fixée par le mainteneur le 17 décembre 2026 : OrbitInk reprend les numéros de CrossPoint,
  sur lequel il se base. Le cycle en cours est aligné sur CrossPoint 2.1.0 : bêtas
  `v2.1.0-beta.N` (la bêta.3 est la première sous ce schéma), candidates `v2.1.0-rc.N`,
  version stable `v2.1.0`, petits correctifs ensuite `v2.1.1`. Comme chez CrossPoint, les
  builds de développement ajoutent la branche et le commit court
  (`2.1.0-beta.3-dev-develop-4be8c60-eego_a4`, `scripts/git_branch.py`) ; jamais de `+` dans
  un numéro, que le firmware lirait comme un compteur. Les tags déjà publiés
  (`v0.1.0-alpha.1`, `v0.1.0-beta.1`, `v0.1.0-beta.2`) gardent leur nom et passent avant
  toute version 2.x. Le firmware ordonne alpha < bêta < rc < finale et classe toute version
  `0.Y.Z` (première numérotation, du 16/12) comme une bêta pour les canaux de mise à jour (`src/network/FirmwareVersion.cpp`,
  test natif `test/firmware_version`).
- Un tag existant n'est jamais réutilisé ni déplacé.
- **Les releases sont construites par la CI** (workflow « Compile Release »,
  `.github/workflows/release.yml`) : le mainteneur le lance depuis `develop` (préversions
  et finale) ou `hotfix/X.Y.Z` (correctif d'urgence) avec le numéro de version. Le workflow
  refuse une version mal formée, la mauvaise branche, un tag existant ou une finale sans
  candidate publiée sur ce code, construit les binaires, leurs `.sha256` et
  l'archive debug (ELF + carte) depuis ce commit exact, et crée un brouillon de release.
  Le mainteneur remplace le texte par les notes de version et publie ; le tag est alors
  créé sur ce commit. Aucun job ne peut viser un autre commit que celui du lancement
  (pas d'entrée « commit source ») ; `test/scripts/test_hyphenation_asset_publication.py`
  le vérifie et exécute les contrôles de version, de branche et de tag.
- Toute alpha, bêta ou RC est une **préversion** GitHub, jamais « latest », et n'est jamais
  servie par le canal OTA stable.
- Tags d'archive (sans release) : `archive/beta` (b22ec18), `archive/design-orbitink-interface`
  (e08d8d7), `archive/docs-orbitink-vision-roadmap` (efdf9de), `archive/tools-metalio-probe`
  (a7d285d), `archive/main` (fb0f6b4). `develop/orbitink-next` a été renommée `develop`
  (même historique).

## 9. Mises à jour OTA

Le mécanisme OTA ne dépend d'aucune branche : il lit les releases GitHub d'OrbitInk.

- Canal **Versions stables** : la release « latest » (jamais une préversion).
- Canal **Versions candidates** : les 5 releases les plus récentes, préversions comprises,
  au niveau bêta ou au-dessus ; **Alpha** à partir du niveau alpha. **Manuel** : carte SD.
- Sélection du binaire propre à l'appareil (`orbitink-<appareil>-v<version>.bin`),
  vérification SHA-256 et de l'appareil visé avant écriture, deux slots et retour à la
  version précédente, sauvegardes des réglages.
- Une release ne porte que les binaires validés à son niveau pour chaque appareil. Une
  release sans le binaire de l'appareil est ignorée par la liste OTA : l'appareil retient
  la plus récente de celles qui le contiennent (`ReleaseJsonParser`, test
  `testReleaseListVisitsEachReleaseWithFirmware`). Limite : seules les 5 dernières releases
  sont lues ; si aucune d'elles ne contient le binaire d'un appareil, il ne voit pas de mise
  à jour candidate et reste sur sa version (le canal stable ou la carte SD restent possibles).

## 10. Appareils validés indépendamment

- EEGO A4 et Metalio E-Ink 4 Plus sont validés séparément : une validation A4 ne vaut pas
  pour la Metalio.
- L'absence de validation d'un appareil ne bloque pas la version stable de l'autre si les
  composants expérimentaux sont isolés.
- Un firmware n'est jamais distribué comme compatible avec un autre appareil.
- L'audio et ses dépendances restent exclus à la compilation des firmwares EEGO A4.

## 11. CI

- `ci-scope.yml` vérifie les liens locaux des documents modifiés pour un push
  documentaire simple sur `develop` si les deux workflows du parent ont réussi.
  Seuls les README racine, CHANGELOG, SCOPE et les fichiers Markdown de `docs/` sont
  éligibles. Les suppressions et `docs/languages.md` déclenchent la suite complète.
  Une base inconnue, plusieurs commits, une pull request ou un lancement manuel
  déclenchent aussi la validation complète. Avant publication, vérifier les deux
  workflows complets sur le commit retenu, en les lançant manuellement si nécessaire.
- `ci.yml` en validation complète : build des deux
  appareils, suite native, tests de fumée de synchronisation, intégration BookOrbit,
  traductions, format, analyse statique.
  Le firmware Metalio n'y est compilé qu'une fois, avec le contrôle de l'image factory de
  l'ESP32-S31 et l'envoi du binaire de test. Les firmwares sont compilés sur tous les cœurs
  du runner (`-j$(nproc)`) ; `release.yml` garde `-j1` jusqu'à une version de test compilée
  en parallèle et validée. Les scénarios BookOrbit tournent en cinq jobs parallèles
  (`run_scenarios.py --shard K/5`), chacun avec son propre serveur fraîchement rempli ; les
  tests au simulateur qui n'ont pas besoin du serveur se répartissent sur deux jobs indépendants (« EEGO A4
  simulator checks »).
  Les compilations natives (simulateurs, tests natifs) passent par ccache
  (`.github/actions/setup-ccache`) : seuls les fichiers modifiés sont recompilés, à
  l'identique d'une compilation complète.
- `metalio.yml` : galerie du simulateur Metalio et tests de fumée sur son écran pour les
  validations complètes sur `develop` et sur demande.
- `metalio-probe.yml` : tests de l'outil `tools/metalio-probe/`, seulement s'il change.
- `release.yml` (section 8, publie aussi les paquets de césure signés sur gh-pages
  quand la clé de signature existe), `build-firmware.yml` (build de test manuel, A4 ou Metalio avec son image factory).

## 12. Documentation tenue à jour

La page d’accueil de `develop`, seule branche permanente de développement, est
[en anglais](../README.md) avec une [version française](../README.fr.md).
Les deux pages se renvoient l’une à l’autre. Elles présentent le projet personnel,
les appareils, les usages, les précautions et les liens vers les versions publiées.
Le calendrier reste dans le [plan d’implémentation](project/IMPLEMENTATION.md).

Tenir à jour le journal des modifications, le périmètre fonctionnel, la documentation
technique, la compatibilité matérielle, la veille externe, les licences, les attributions,
les rapports de tests et d’audit, les captures du simulateur et le référentiel graphique.
Distinguer les fonctionnalités prévues, développées, testées, validées sur appareil et
publiées. Conserver les références historiques aux branches et aux commits.

Les notes de version de chaque publication restent en anglais.

## 13. Séquence jusqu'à la version stable 2.1.0

Fixée par le mainteneur le 13 décembre 2026, complétée le 16 décembre 2026, numéros repris de CrossPoint le 17 décembre 2026 :

| Version | Contenu |
| --- | --- |
| bêta.3 (`2.1.0-beta.3`) | Fonctions, corrections et améliorations déjà identifiées (migration vers `/.orbitink/`, TLS, séries et continuité de lecture, thème unique, tests absents de la CI, retouches des essais de la bêta.2…) |
| bêta.4 (`2.1.0-beta.4`) | Derniers ajouts fonctionnels ; référence des mesures de la bêta.5 |
| bêta.5 (`2.1.0-beta.5`) | Audit intégral, optimisation, fiabilisation, nettoyage du dépôt. **Gel fonctionnel** : aucune fonction nouvelle à partir de cette bêta, aucune suppression sans accord du mainteneur |
| RC (`2.1.0-rc.N`) | Validation finale et audit indépendant ; `develop` gelée (section 5) |
| `2.1.0` | Version stable construite depuis `develop` sur le code de la RC validée, après validation explicite du mainteneur |

Ensuite seulement, une phase d'intégration de ce que les autres projets suivis apportent de
positif. Détail dans le [plan d’implémentation](project/IMPLEMENTATION.md) et le [plan de la bêta.5](project/beta5-plan.md). Les anciens rapports et feuilles de route restent accessibles depuis le [dossier projet](project/README.md).

## 14. Priorités

Stabilité, sécurité, qualité du code, performances, autonomie, protection des données et
fiabilité passent avant tout le reste.
