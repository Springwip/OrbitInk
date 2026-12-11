# Lot 5 — Firmware Management

Branche `develop/orbitink-next`. Statuts : Planifié, En développement, Implémenté, Tests
automatiques, Simulateur, Appareil, Dans main, Publié.

## 5a — Compatibilité du serveur BookOrbit

Statut : Implémenté · Tests automatiques · Simulateur. Appareil : à valider.

Le firmware interrogeait déjà `GET /api/v1/koreader/plugin/version` une fois par démarrage,
au premier échange de surlignements, pour savoir si le serveur accepte `sidecarState`
(BookOrbit 3.5.0 et suivants). Il gardait la réponse en RAM seulement. Il en garde
maintenant l'essentiel sur la carte, dans `/.crossink/server.txt` (une ligne : heure,
route présente, nombre de capacités, `sidecarState`, `serverVersion`), et l'affiche :

- Centre de diagnostic : ligne **Serveur BookOrbit** (« v3.6.1, compatible ») ;
- rapport (`[bookorbit_sync]`, ligne `server=...`) ;
- portail web (`/api/diagnostics`, objet `sync.server`) et page d'accueil du portail.

Verdicts, tirés uniquement de la réponse réelle du serveur :

| Verdict | Condition | Affichage |
| --- | --- | --- |
| Pas encore vérifié | aucune réponse enregistrée | « Pas encore vérifié (prochaine synchro) » |
| Pas d'info de version | `plugin/version` répond 404 | « Pas d'info de version (serveur trop ancien ?) » |
| Partiel | la route répond sans `sidecarState` | « vX, antérieur à 3.5 (partiel) » : la suppression volontaire de tous les surlignements d'un livre peut être annulée par le serveur |
| Compatible | la route répond avec `sidecarState` | « vX, compatible » |

`sidecarState` est la seule capacité facultative que ce firmware lit ; les autres capacités
annoncées par le serveur (catalogue, signets, lecture à voix haute…) ne changent rien à son
comportement et ne sont que comptées. Aucune requête n'est ajoutée : la vérification suit
la synchro. Le fichier n'est réécrit que si la réponse change (pas d'écriture SD à chaque
démarrage) ; l'heure enregistrée est donc celle du dernier changement vu. Un échec réseau
ne modifie pas le fichier.

Code : `lib/SyncLog/BookOrbitServerInfo.{h,cpp}` (format, lecture, verdict ; tampons fixes
de 96 o sur la pile, aucune allocation), `BookOrbitSyncClient::acceptsSidecarState()` (le
filtre JSON lit aussi `serverVersion`), `Diagnostics::capture()`, `DiagnosticsActivity`,
`CrossPointWebServer`, `web/pages/home.js`. Chaînes : `STR_DIAG_SERVER*` (anglais,
français).

Tests : `DiagnosticsTest` (`BookOrbitServerInfo.*`, 3 tests : aller-retour avec une
version contenant un espace, les quatre verdicts, lignes refusées et version nettoyée).
Simulateur (profil EEGO A4, serveur BookOrbit factice) : synchro BookOrbit depuis le menu
du lecteur → `GET /plugin/version` → `server.txt` écrit
(`version=v3.6.1 caps=4 sidecar=1`) → ligne « v3.6.1, compatible » dans le Centre de
diagnostic.

![Centre de diagnostic, ligne Serveur BookOrbit, simulateur EEGO A4](images/sim-a4-server-compat.png)

*Capture du simulateur, profil EEGO A4, serveur factice.*

Mesures : image EEGO A4 6 068 208 o (+2 912 o par rapport au lot 4b), RAM statique +8 o.

À vérifier sur l'appareil :

1. Synchroniser un livre avec BookOrbit (menu du lecteur > BookOrbit Sync) ; ouvrir
   Réglages > Système > Diagnostic > Centre de diagnostic : la ligne Serveur BookOrbit
   montre la version du serveur et « compatible » (serveur ≥ 3.5.0).
2. Redémarrer sans Wi-Fi : la ligne garde la même valeur.
3. Portail web : la ligne « BookOrbit server » de l'accueil et `sync.server` de
   `/api/diagnostics` donnent la même information.

Limites : la vérification n'a lieu qu'avec un échange de surlignements (synchro depuis le
lecteur ou à la mise en veille) ; pas de bouton « vérifier maintenant », qui demanderait
d'ouvrir le Wi-Fi depuis le Centre de diagnostic. Le serveur ne publie pas de version
minimale pour le firmware : le verdict ne couvre que `sidecarState`.

## Suite du lot

| Besoin | Statut |
| --- | --- |
| Retour à la version précédente (emplacement OTA inactif, après vérification de son en-tête) | Planifié |
| Canaux de mise à jour | Planifié (aujourd'hui : « Inclure les pré-versions » et mise à jour par carte SD) |
| Caches orphelins | Planifié |
| Nouveautés par appareil | Planifié |

## 5b — Sauvegarde des réglages avant mise à jour, avec restauration

Statut : Implémenté · Tests automatiques · Simulateur. Appareil : à valider.

Avant chaque mise à jour du firmware (OTA depuis Réglages > Système > Rechercher les mises
à jour, et mise à jour par carte SD), le lecteur copie ses fichiers de réglages dans un
dossier versionné, `/.crosspoint/backups/settings-<n>/`, avec un manifeste `backup.txt`
(version du firmware, heure, motif, nombre de fichiers) écrit en dernier : un dossier sans
manifeste lisible est une sauvegarde interrompue, ignorée. Un échec de sauvegarde est
journalisé mais ne bloque pas la mise à jour.

Fichiers copiés : `crossink-settings.json` (préférences), `ttf-rendering.json` (si les
polices vectorielles sont compilées), `wifi.json`, `opds.json`, `koreader.json`,
`bookorbit.json` — ceux qui existent. Pas `state.json` ni `recent.json` (session), ni les
statistiques, surlignements ou caches : une restauration de réglages ne doit pas les faire
reculer. Les identifiants sont copiés tels qu'ils sont stockés (obfusqués), à côté des
originaux, dans le dossier caché `.crosspoint` que le portail web ne sert pas.

Réglages > Système > **Sauvegardes des réglages** : « Sauvegarder maintenant », puis les
sauvegardes complètes, la plus récente d'abord (« 2026-12-11 13:56, 0.1.0-alpha.1, avant
mise à jour »). Choisir une sauvegarde demande confirmation (« Restaurer et redémarrer ») ;
le lecteur sauvegarde d'abord les réglages en place (motif « avant restauration », donc la
restauration s'annule de la même façon), remet chaque fichier par la même écriture
atomique que les magasins de réglages (`.tmp` puis bascule avec `.bak`), puis redémarre
aussitôt, avant que les valeurs encore en RAM ne soient réécrites. Cinq sauvegardes sont
gardées ; la plus ancienne part quand une sixième est créée.

Code : `lib/SettingsBackup/SettingsBackupFormat.h` (manifeste, noms de dossiers ; pur),
`src/util/SettingsBackup.{h,cpp}` (copie par blocs de 1 Ko alloués à la demande, liste,
rotation, restauration), `SettingsBackupActivity` (liste d'options et dialogue de
confirmation existants), appels dans `OtaUpdateActivity::runUpdateInstall()` et
`SdFirmwareUpdateActivity::performUpdate()`. Chaînes `STR_SETTINGS_BACKUP*`,
`STR_SETTINGS_RESTORE*` (anglais, français).

Tests : `DiagnosticsTest` (`SettingsBackupFormat.*`, 3 tests : manifeste aller-retour,
manifestes incomplets refusés, noms de dossiers). Simulateur (profil EEGO A4) :
« Sauvegarder maintenant » → `settings-1` (4 fichiers) ; `uiTheme` modifié à la main dans
`crossink-settings.json` ; restauration de `settings-1` → `settings-3` (« avant
restauration ») contient la valeur modifiée, le fichier en place a retrouvé celle de la
sauvegarde, le simulateur redémarre.

![Liste des sauvegardes, simulateur EEGO A4](images/sim-a4-settings-backups.png)
![Confirmation de restauration, simulateur EEGO A4](images/sim-a4-settings-restore.png)

*Captures du simulateur, profil EEGO A4.*

Mesures : image EEGO A4 6 076 176 o (+7 968 o par rapport au lot 5a), RAM statique +24 o.
Une sauvegarde : quelques fichiers de moins de 10 Ko, tampon de 1 Ko libéré à la fin ; la
liste tient sur la pile (5 entrées de 48 o).

À vérifier sur l'appareil :

1. Réglages > Système > Sauvegardes des réglages > Sauvegarder maintenant : une ligne
   « …, manuelle » apparaît en tête.
2. Changer un réglage visible (thème, police), restaurer la sauvegarde : le lecteur
   redémarre avec l'ancien réglage ; une ligne « avant restauration » est ajoutée.
3. Lancer une mise à jour OTA ou par carte SD : une ligne « avant mise à jour » apparaît
   après le redémarrage, avec la version d'avant.
4. Wi-Fi et compte BookOrbit fonctionnent toujours après une restauration.

Limites : l'écran de liste marque la première ligne « Sélectionné » (comportement de la
liste d'options partagée). Le retour à l'emplacement OTA précédent n'est pas encore codé :
restaurer les réglages ne change pas de firmware.
