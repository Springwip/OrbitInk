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
| 5b. Copie versionnée des réglages avant chaque mise à jour, avec restauration | Planifié |
| Retour à la version précédente (emplacement OTA inactif, après vérification de son en-tête) | Planifié |
| Canaux de mise à jour | Planifié (aujourd'hui : « Inclure les pré-versions » et mise à jour par carte SD) |
| Caches orphelins | Planifié |
| Nouveautés par appareil | Planifié |
