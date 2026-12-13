# Cycle de développement, branches et releases d'OrbitInk

Document de référence, permanent, défini par le mainteneur le 12 décembre 2026 (précisé le même
jour à 17:35Z : l'intégration dans `beta` est automatique après validation technique). Il s'applique à
toutes les sessions de développement, présentes et futures. En cas de conflit avec un
autre document du dépôt, celui-ci prévaut ; seule une nouvelle décision du mainteneur peut le
modifier.

## 1. Branches permanentes

| Branche | Rôle | Niveau de release |
| --- | --- | --- |
| `develop/orbitink-next` | Tout le développement : fonctions, corrections, optimisations, reprises de projets externes, tests, documentation | `X.Y.Z-alpha.N` |
| `beta` | Validation physique, puis consolidation finale (Release Candidate) | `X.Y.Z-beta.N`, puis `X.Y.Z-rc.N` |
| `main` | Firmware stable uniquement | `X.Y.Z` |

Aucune autre branche permanente. Une branche temporaire reste exceptionnelle, justifiée
techniquement, et n'est supprimée qu'après intégration vérifiée, sans perte de travail.
Il n'y a pas de branche RC : la phase RC se déroule sur `beta`.

## 2. Promotions : ce qui est automatique, ce qui revient au mainteneur

- **`develop/orbitink-next` → `beta` : automatique** une fois le travail techniquement
  validé (compilations des deux appareils, tests automatisés, non-régression, mesures),
  avec un bilan complet publié au moment de l'intégration.
- **Réservé au mainteneur**, car lié à ses essais sur les appareils physiques :
  1. Validation des essais physiques d'une préversion beta (condition pour passer en
     phase Release Candidate).
  2. Validation finale de la version candidate.
  3. Autorisation d'intégrer dans `main`.
  4. Autorisation de publier une release stable.

Une validation intermédiaire n'autorise jamais l'étape suivante. Des tests automatisés
réussis ne valent jamais validation physique, et une compilation réussie ou un essai sur
simulateur n'est jamais présenté comme tel. Le travail technique est conduit en
autonomie, sans solliciter le mainteneur pour les choix courants.

## 3. Alpha — `develop/orbitink-next`

- Lots traités séparément, commits identifiables, cohérents et réversibles.
- Après chaque lot : compilations des deux appareils, tests automatisés, contrôles de
  performance (flash, réserve OTA, RAM, PSRAM, temps), non-régression, captures des
  simulateurs étiquetées comme telles.
- Une release éventuelle depuis cette branche est une préversion `X.Y.Z-alpha.N`, jamais
  présentée comme stable.
- Fin du développement : **bilan complet** (contenu, commits, mesures, tests, écarts,
  limites, points à valider sur appareil), puis intégration dans `beta` sans attendre,
  dès que la validation technique est acquise.

## 4. Beta — validation physique sur `beta`

Une fois la validation technique acquise :

- Intégrer dans `beta` la totalité du lot validé (fusion, jamais de rebase), vérifier la
  cohérence et l'absence de perte, recompiler et retester après intégration.
- Publier des préversions `X.Y.Z-beta.N`, chacune avec : firmware de chaque appareil
  concerné, commit Git exact, empreintes SHA-256, changelog, limites connues, résultats des
  tests automatisés, instructions d'installation et de récupération, protocole d'essais
  physiques. Conserver les ELF et cartes de liaison des binaires distribués.
- Le mainteneur réalise les essais réels : stabilité, réactivité, autonomie, ergonomie, mémoire,
  synchro BookOrbit, nouvelles fonctions, migration des données, comportement après
  redémarrage.
- Pendant la validation : aucune nouvelle fonction dans `beta` ; les nouveaux travaux
  restent sur `develop/orbitink-next`. Chaque correction est identifiée, testée, publiée
  sous un nouveau numéro `beta.N+1` et reportée dans `develop/orbitink-next`.
- Passage en RC seulement après validation explicite de la phase beta.

## 5. Release Candidate — audit final sur `beta`

- Préversions `X.Y.Z-rc.N`. Aucune nouvelle fonction.
- Audit approfondi de **tout** le firmware candidat (pas seulement des derniers
  changements) : qualité et cohérence du code, erreurs, régressions, fuites et
  dépassements mémoire, RAM/PSRAM, réserve flash, ressources, performances, sécurité TLS
  et réseau, protection des données et identifiants, fiabilité du stockage, résistance
  aux interruptions, gestion d'erreurs, récupération, synchro BookOrbit, exactitude des
  statistiques, dépendances, licences et attributions, composants inutiles, exclusions
  matérielles par firmware, CI/CD, documentation.
- Campagne complète : tests automatisés, non-régression, simulateurs. Jamais de test
  supprimé, désactivé ou assoupli pour réussir. Toutes les anomalies corrigées ; une
  correction qui change un comportement validé sur appareil exige de nouveaux essais
  physiques.
- Rapport final détaillé, puis attente de la validation finale du mainteneur.

## 6. Final — `main`

- Après autorisation finale : intégrer dans `main` la version candidate validée, à
  l'identique ; seules les différences strictement nécessaires (numéro de version,
  documentation) sont admises, identifiables et contrôlées.
- Dernières vérifications : compilation, tests, intégrité des binaires.
- Publication de `X.Y.Z` uniquement après autorisation explicite.

## 7. Versionnement et canaux OTA

- Versionnement sémantique ; quatre niveaux : alpha (`develop/orbitink-next`), beta et
  RC (`beta`), final (`main`).
- Toute release alpha, beta ou RC est marquée **préversion** sur GitHub, jamais
  « latest », et ne doit jamais être servie par le canal OTA stable.
- Le mécanisme de mise à jour doit choisir le firmware du bon appareil, de la bonne
  version et du canal autorisé (voir le lot 5e, canal de mise à jour).
- Un tag existant n'est jamais réutilisé pour un autre binaire ; chaque release reste
  traçable jusqu'à son commit et ses artefacts de compilation.

## 8. Appareils validés indépendamment

- EEGO A4 et Metalio E-Ink 4 Plus sont validés séparément : une validation A4 ne vaut pas
  pour la Metalio.
- L'absence de validation d'un appareil ne bloque pas la version stable de l'autre si les
  composants expérimentaux sont isolés.
- Un firmware n'est jamais distribué comme compatible avec un autre appareil.
- L'audio et ses dépendances restent exclus à la compilation des firmwares EEGO A4.

## 9. Documentation tenue à jour

README propre à chaque branche, feuille de route, changelog, périmètre fonctionnel,
documentation technique, matrice de compatibilité matérielle, registre de veille externe,
licences et attributions, rapports de tests et d'audit, captures authentiques des
simulateurs. Chaque fonction est qualifiée sans ambiguïté : prévue, développée, testée,
validée physiquement, publiée.

Les notes de version de chaque publication (alpha, bêta, RC, finale) sont toujours
rédigées en anglais, comme le README et le dépôt.

## 10. Priorités

Stabilité, sécurité, qualité du code, performances, autonomie, protection des données et
fiabilité passent avant tout le reste.

## Application au cycle en cours (12 décembre 2026)

La préversion en préparation suit déjà ce processus : fin de R3 (portail bilingue
compris), audit avec P9/P10 et validation technique sur `develop/orbitink-next`, bilan
complet, intégration dans `beta`, puis préversion `X.Y.Z-beta.N` pour les essais physiques
du mainteneur ; rien dans `main` sans sa validation. Le cycle suivant (TLS, migration
`/.orbitink/`, séries) est décrit dans la [feuille de route](orbitink-next/feuille-de-route.md),
section 12.
