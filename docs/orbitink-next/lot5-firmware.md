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

*Capture du simulateur `eego-a4-simulator` (552×768, thème BookOrbit), serveur factice.*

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
| Canaux de mise à jour | Planifié (aujourd'hui : « Inclure les pré-versions » et mise à jour par carte SD) |
| Caches orphelins | Implémenté (5d) |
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

*Captures du simulateur `eego-a4-simulator` (552×768, thème BookOrbit).*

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

## 5c — Retour à la version précédente

Statut : Implémenté · Simulateur (écran « aucune autre version » seulement). Appareil : à
valider, **le changement d'emplacement lui-même n'a pu être exercé qu'en lecture du code**.

Une mise à jour (OTA ou carte SD) écrit l'emplacement OTA inactif puis bascule `otadata`
(`ota_boot::switchTo`) : la version précédente reste entière dans l'autre emplacement
jusqu'à la mise à jour suivante. Réglages > Système > **Version précédente** :

1. lit l'image de l'autre emplacement et la vérifie comme un fichier de mise à jour
   (`firmware_flash::validatePartitionImage`, même code que `validateOpenImageFile` :
   en-tête, puce, table des segments, somme de contrôle, SHA-256 final, étiquette de carte
   `eego_a4`) ;
2. affiche sa version, lue dans une étiquette `ORBITINK-VERSION-V1:<version>;` désormais
   gravée dans chaque image (la description d'application ESP porte la version et la date
   des bibliothèques Arduino précompilées, pas celles d'OrbitInk : elle n'est pas utilisée) ;
   une image antérieure à cette fonction s'affiche « une version antérieure à cette
   fonction » ;
3. après confirmation (« Changer et redémarrer ») : sauvegarde des réglages (motif « avant
   mise à jour »), nouvelle vérification de l'image, bascule d'`otadata`, redémarrage.
   Rien n'est écrit si l'image est refusée ; l'écran donne alors le code (`BAD_SHA`…).

Code : `FirmwareFlasher` (le validateur devient un modèle sur la source d'octets : fichier
SD ou `PartitionSource`, dont la taille est calculée depuis la table des segments ;
`otherAppPartition()`, `bootOtherPartition()`), `FirmwareVersionTag.{h,cpp}` (étiquette
définie dans `util/BuildInfo.cpp`, seul fichier qui reçoit la macro de version),
`FirmwareRollbackActivity`. Le simulateur n'a pas d'emplacements OTA : l'écran y dit
toujours « Aucune autre version installée ».

Vérifications hors appareil : `OtaStagingGuardTest` (ordre validation → flash du chemin SD
inchangé) passe ; le calcul de taille de `PartitionSource` rejoue en Python sur
`firmware.bin` donne exactement la taille du fichier (6 081 440 o) ; l'étiquette de version
est présente une fois dans l'image.

![Version précédente, simulateur EEGO A4](images/sim-a4-previous-version.png)

*Capture du simulateur `eego-a4-simulator` (552×768, thème BookOrbit ; pas d'emplacement OTA dans le simulateur).*

Mesures : image EEGO A4 6 081 440 o (+5 264 o par rapport au lot 5b), RAM statique +24 o.
La vérification lit l'emplacement par blocs de 4 Ko (tampon libéré ensuite) : environ
6 Mo de flash et un SHA-256, quelques secondes.

À vérifier sur l'appareil (prévoir le câble USB et l'image de secours) :

1. Version précédente juste après une première installation par câble : « Aucune autre
   version installée » ou image refusée, sans écriture.
2. Installer une version N+1 par carte SD, puis Version précédente : la version N s'affiche
   (ou « antérieure à cette fonction ») ; changer : le lecteur redémarre sur N, une
   sauvegarde des réglages « avant mise à jour » existe.
3. Refaire Version précédente depuis N : retour sur N+1.
4. Diagnostic : la ligne Firmware indique l'emplacement en cours (`app0`/`app1`).

Limites : seulement deux emplacements (version précédente unique) ; si le chargeur
d'amorçage refusait l'image choisie, il démarre l'autre emplacement valide (comportement
ESP-IDF, non vérifié sur l'A4).

### 5c — Compatibilité des données avec la version précédente (vérification)

Demande de Joel (11/12/2026) : vérifier qu'un retour à la version précédente garde les
données persistantes, les réglages, les caches et les langues.

Lecture du code (`develop/orbitink-next` à 5193d8f contre `main` à 28defb8) :

| Donnée | Résultat |
| --- | --- |
| Réglages (`crossink-settings.json`) | Mêmes clés écrites des deux côtés. Les réglages propres à Next (journal de diagnostic) sont des clés JSON en plus : une version plus ancienne les ignore ; si elle réenregistre ses réglages, elle les perd et Next reprend ses valeurs par défaut (journal éteint, anonymisation active). Aucun réglage commun ne change de sens. |
| Pages d'accueil BookOrbit (`bookorbit_home_pages.bin`, version 4) | Format inchangé. La mise en page « Essentiel » (n° 11) est inconnue d'une version antérieure : une page *personnalisée* qui l'utilise y est ignorée et remplacée par son modèle ; les pages par défaut prennent simplement l'ancien accueil. |
| Caches EPUB, index de bibliothèque, statistiques, `.qidx` des dictionnaires | Aucune version de format modifiée par Next : réutilisés tels quels. |
| Fichiers ajoutés par Next (`/.crosspoint/diagnostics/`, `power.csv`, `bench.csv`, `/.crosspoint/backups/`, `/.crossink/server.txt`) | Ignorés par une version antérieure, retrouvés au retour. |
| Langue | `main` comme `beta` ont l'anglais et le français intégrés : rien à télécharger. Une version encore plus ancienne sans français intégré cherche le paquet sur la carte et, s'il manque, s'affiche en anglais en gardant le choix « français » (comportement de `main`). |

Essai au simulateur (`eego-a4-simulator`, même carte de test pour les deux binaires) :
Next en français, dictionnaire choisi et indexé, livre ouvert puis avancé ; puis le binaire
de `main` (28defb8) sur la même carte : démarrage sans erreur autre que les journaux de
langue habituels, accueil en français (ancienne mise en page), livre rouvert à la même
page (chapitre 1, 1/4), recherche dans le dictionnaire immédiate avec le `.qidx` construit
par Next ; puis retour à Next : accueil « Essentiel », même page. Réglages identiques à
l'octet après l'aller-retour.

Limites : essai sur `main` seulement, pas sur une version plus ancienne ; le simulateur
n'a pas d'emplacements OTA, le basculement lui-même reste à vérifier sur l'A4 (procédure
de la section 5c).

## 5d — Caches des livres retirés

Statut : Implémenté · Simulateur. Appareil : à valider.

Quand un livre est supprimé ou déplacé hors de la carte, son cache de lecture
(`/.crosspoint/epub_<hash>/` : sections mises en page, images, table des matières) reste en
place. Réglages > Système > Fichiers et cache > **Caches des livres retirés** les retrouve
et libère l'espace :

1. Recherche : chaque `/.crosspoint/epub_*` qui a enregistré le chemin de son livre
   (fichier de chemin de progression écrit par la synchro) est orphelin si ce chemin
   n'existe plus sur la carte. La taille comptée est celle des fichiers dérivés seulement.
2. Écran : « 1,2 Mo peuvent être libérés », « Livres absents de la carte : 3 », « La
   progression et les statistiques sont conservées. », boutons **Libérer** et **Annuler**.
3. Libération : `clearBookCachePreservingUserState()` (la fonction déjà utilisée par
   « Vider le cache » du livre) supprime les fichiers dérivés et garde progression, chemin
   de progression, statistiques, état de synchro, historique du dictionnaire et réglages du
   livre. Un livre remis sur la carte au même chemin se rouvre à la même page.

Journal : `[ORPHAN] Found N caches, B bytes` puis `[ORPHAN] Cleaned N caches, B bytes,
F failed`.

Code : `src/util/OrphanCaches.{h,cpp}` (parcours unique pour la recherche et la
libération), `src/activities/settings/OrphanCachesActivity.{h,cpp}`,
`ProgressBookIterator::recordedPath()`, `isBookUserStateFileName()` dans
`BookCacheUtils`.

Mesures (EEGO A4, build de production) : image 6 145 312 o (+5 120 o par rapport au lot
4i), RAM statique +24 o. Aucune mémoire hors de l'écran ; la recherche lit les dossiers un
par un sur la boucle principale (pas de tâche ni de tampon).

Essai au simulateur (`eego-a4-simulator`, carte de test avec trois tomes d'une série) :
tome 3 ouvert, puis retiré de la carte ; recherche : 1 cache (635 o) ; libération : fichiers
dérivés supprimés, progression, statistiques, synchro et chemin conservés ; nouvelle
recherche : aucun cache ; les 14 fichiers des caches des autres livres intacts ; tome 3
remis sur la carte : il se rouvre. Test de fumée du simulateur complet : réussi.

![Caches des livres retirés, simulateur EEGO A4](images/sim-a4-orphan-caches.png)

*Capture du simulateur `eego-a4-simulator` : trouvés, libérés, retour dans Fichiers et
cache, nouvelle recherche.*

À vérifier sur l'appareil :

1. Ouvrir un livre, le supprimer de la carte (portail web ou ordinateur), lancer Caches
   des livres retirés : le livre est compté, la taille est plausible.
2. Libérer, puis relancer : « Aucun cache de livre retiré ».
3. Remettre le livre au même chemin : il se rouvre à la même page ; Statistiques garde son
   temps de lecture ; la synchro BookOrbit reprend sans doublon.
4. Durée de la recherche avec une grande bibliothèque (plusieurs centaines de caches) :
   la noter dans le journal de diagnostic.

Limites : seulement les caches EPUB qui ont un fichier de chemin de progression (écrit à
la première synchro ou sauvegarde de progression) ; un cache sans ce fichier n'est pas
compté, faute de pouvoir savoir à quel livre il appartient. Les caches XTC et TXT ne sont
pas traités. Un livre renommé ou déplacé est vu comme retiré (son ancien cache est libéré,
le nouveau chemin crée un nouveau cache, comme avant). Les fichiers de progression et de
statistiques des livres retirés restent sur la carte : quelques centaines d'octets par
livre.
