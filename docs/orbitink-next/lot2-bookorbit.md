# Lot 2 — BookOrbit Advanced

Branche `develop/orbitink-next`. Statuts : Planifié, En développement, Implémenté, Tests
automatiques, Simulateur, Appareil, Dans main, Publié.

## Inventaire de départ

La synchro BookOrbit existante couvre déjà la synchro différentielle (flux de
progression par curseur), la file persistante et la reprise (`SyncPending`, file de
statistiques, téléchargements repris), la déduplication et les conflits (`SyncParked`,
Smart sync) et la protection de la progression (`KeptPosition`, écritures atomiques).
Le lot ne refait rien de cela ; il ajoute ce qui manque (voir la feuille de route, §3 et §4).

## 2a — Télécharger les livres manquants (bibliothèque hors ligne)

Statut : Implémenté · Simulateur (serveur BookOrbit simulé). Appareil : à valider.

Dans le catalogue BookOrbit, toute liste servie par le serveur (collection, SmartScope,
série, auteur, bibliothèque, étagère « à lire », recherche) propose dans son menu de tri
la ligne **Télécharger les livres manquants**. L'appareil :

1. lit les pages de la liste dans l'ordre du serveur (50 pages au plus) et garde les livres
   absents de la carte, selon l'index de téléchargement et la détection existante ;
2. télécharge jusqu'à 30 livres par passage, l'un après l'autre, avec l'écran de
   téléchargement habituel et le compteur « Livre n sur N » ; Retour annule ;
3. enregistre sans le retélécharger un livre déjà présent au chemin donné par le serveur ;
4. s'arrête si la carte est pleine ;
5. revient sur la liste, à la même ligne, avec un bilan (« 5 livres sur 5 téléchargés »,
   « relancer pour la suite », échecs, carte pleine, ou « tous les livres sont sur
   l'appareil »).

Chaque téléchargement passe par le transfert existant (`BookOrbitCatalogDownload::transfer`) :
fichier préparé à part, vérifié comme EPUB avant d'être mis en place, reprise sur coupure,
index des téléchargements et bibliothèque mis à jour. API utilisées, toutes existantes
dans BookOrbit 3.12 : `plugin/catalog/books` (filtres), `plugin/catalog/books/:id`,
`plugin/catalog/files/:id/download`.

Mesures : image EEGO A4 6 052 320 o (+2 512 o par rapport au lot 1), RAM statique +8 o.
Mémoire pendant un passage : la liste des livres à télécharger (30 identifiants et titres
au plus) ; la liste affichée est libérée pendant chaque transfert, comme pour un
téléchargement unique.

Tests : simulateur EEGO A4 contre un serveur BookOrbit simulé (5 livres dans une
collection) : 5 sur 5 téléchargés et rangés, puis un second passage qui ne télécharge
rien et l'annonce. Captures : fichiers du projet `orbitink-next/lot2-captures/` et
`docs/orbitink-next/images/`.

À valider sur l'appareil : une collection réelle de plus de 30 livres (deux passages),
l'annulation au milieu d'un livre (reprise au passage suivant), la carte pleine, la durée
et l'autonomie consommée par passage.

Limites : passage lancé à la main (pas de synchro automatique d'une collection, qui
demanderait de réveiller le Wi-Fi sans l'utilisateur) ; pas de quota en Mo (l'espace libre
d'une carte FAT32 est trop long à compter) : la limite de 30 livres et l'arrêt sur carte
pleine en tiennent lieu.

## 2b — Historique de synchronisation sur l'appareil

Statut : Implémenté · Tests automatiques · Simulateur. Appareil : à valider.

Réglages > Système > Diagnostic > **Historique de synchro** affiche les 60 dernières
requêtes BookOrbit, la plus récente en haut : ce qui a été fait (progression reçue ou
envoyée, progression d'un livre, connexion, création de compte, extraits, statistiques de
lecture, synchro complète), le résultat (OK, pas de connexion, connexion refusée, erreur
du serveur, rien sur le serveur, interrompue, etc.), l'heure locale (fuseau des réglages
de l'horloge) et le code HTTP. Si l'horloge n'était pas réglée, la ligne indique le temps
écoulé depuis le démarrage.

Source : le journal existant `/.crossink/sync.log`, que les clients de synchro écrivent
déjà ; aucun nouveau fichier, aucune écriture supplémentaire. L'écran lit les 8 derniers
Ko du fichier à l'ouverture et libère tout en le quittant. Analyse d'une ligne :
`lib/SyncLog/SyncLogEntry.h`, couverte par deux tests natifs (`test/diagnostics`).

Mesures : image EEGO A4 6 059 296 o (+6 976 o par rapport au lot 2a), RAM statique
+48 o. Pendant l'affichage : 60 entrées de 104 o (6,1 Ko) et un tampon de 8 Ko le temps de
la lecture.

Capture : `docs/orbitink-next/images/sim-a4-sync-history.png` (simulateur `eego-a4-simulator`, journal
d'exemple).

À valider sur l'appareil : contenu après une vraie synchro BookOrbit, heure locale avec
le fuseau réglé, durée d'ouverture avec un `sync.log` de plusieurs centaines de Ko.

Limites : lecture seule, sans filtre ; seules les requêtes que le journal garde sont
visibles (il tourne à sa taille maximale).

## 2c — Continuité de lecture

Statut : Implémenté · Simulateur (serveur BookOrbit simulé). Appareil : à valider.

Un livre téléchargé depuis le catalogue BookOrbit reprend là où il a été lu ailleurs :

1. juste après le téléchargement, Wi-Fi encore actif, l'appareil demande au serveur la
   position du livre (`GET /syncs/progress/:document`, la requête de Sync Book) ;
2. s'il y en a une, elle est gardée dans `sync_parked.bin`, le mécanisme existant des
   positions distantes en attente ;
3. à la première ouverture, le lecteur propose « Progression trouvée ! Reprendre à 42 %
   (Boox Go Color 7) ? » avec « Rester ici » ou « Continuer » ; c'est la proposition
   existante, avec ses règles (rien n'est proposé si l'appareil est déjà plus loin) ;
4. un livre touché sur l'accueil BookOrbit (« Lu ailleurs », « Continuer la lecture »,
   étagères) et qui a une position sur le serveur s'ouvre directement après le
   téléchargement ; sans position, l'accueil revient comme avant.

Changement de règle : jusqu'ici une position gardée n'était proposée que pour un livre
dans un dossier dont la première synchro complète est faite. Elle l'est désormais aussi
pour un livre venu du catalogue BookOrbit (`BookOrbitDownloadIndex::hasPath`), qui n'a
pas été tenu hors synchro volontairement. Aucune nouvelle chaîne à traduire.

Mesures : image EEGO A4 6 060 592 o (+1 296 o par rapport au lot 2b), RAM statique
inchangée. Coût à l'exécution : une
requête de progression par téléchargement unitaire ; rien à l'ouverture d'un livre sans
position gardée.

Tests : simulateur contre le serveur simulé (position 42 % depuis « Boox Go Color 7 »).
Téléchargement depuis le catalogue, position gardée (journal « Kept remote position
0.4200 »), proposition affichée à l'ouverture, « Continuer » applique la position
(chapitre 2, page 2/3), « Rester ici » garde le début et retire la position gardée.
Captures : `orbitink-next/lot2-captures/` et `docs/orbitink-next/images/`.

À valider sur l'appareil : un vrai livre en cours sur le Boox (KOReader) puis
téléchargé sur l'A4 ; l'ouverture directe depuis l'accueil BookOrbit, qui n'a pas pu
être pilotée dans le simulateur (l'accueil y est vide sans instantané du serveur) ; la
précision de la position avec des polices différentes.

Limites : le téléchargement par lot (2a) ne demande pas les positions (30 requêtes de
plus), une synchro complète les récupère ; un livre déjà sur la carte garde le
comportement existant (Sync Book ou synchro complète) ; 32 positions gardées au plus,
la plus ancienne part.

## 2d — Paramètres dans le nuage : besoin serveur

Statut : Planifié côté firmware ; bloqué par le serveur. Ce document est le livrable du
lot : aucun code firmware, aucune API inventée.

Constat (serveur BookOrbit lu au commit 44af64f du 11 décembre 2026) : avec les
identifiants KOReader, la seule route par appareil est
`GET/PUT /api/v1/koreader/plugin/delivery-settings/:deviceId`. Elle ne stocke qu'une
valeur fermée, `readAloudDelivery`, validée par le serveur (une valeur inconnue est
refusée). Il n'y a aucun stockage libre de paramètres d'appareil. Les préférences du
lecteur web (`/api/v1/reader/preferences/...`) ont leur propre schéma et demandent une
session web : les utiliser serait détourner l'API.

### Ce qu'il faudrait côté serveur

`GET /api/v1/koreader/plugin/device-settings/:deviceId` et
`PUT /api/v1/koreader/plugin/device-settings/:deviceId`, protégées par
`KoreaderAuthGuard` comme les autres routes du plugin.

- Corps : `{ "schema": "orbitink-settings/1", "revision": 12, "updatedAt": "...",
  "common": { ... }, "device": { ... } }`. Le serveur stocke `common` et `device` tels
  quels (JSON opaque, 16 Ko au plus) sans les interpréter.
- `common` est partagé par tous les appareils du compte ; `device` est propre à
  `:deviceId` (`crossink-<MAC>`, l'identifiant déjà envoyé au catalogue).
- Conflits : le `PUT` envoie `baseRevision` ; le serveur répond `409` avec la version
  courante si elle a changé, sinon il incrémente `revision`.
- `GET` répond `404` tant que rien n'a été enregistré.

### Répartition prévue des réglages

| Partagés (`common`) | Propres à l'appareil (`device`) |
| --- | --- |
| Police, taille, interligne, espacements, marges, alignement, césure, styles de l'éditeur | Orientation, échelle de l'interface, inversion, correctif « sunlight fading », fréquence de rafraîchissement |
| Barre d'état, formats de date et d'heure | Éclairage et sa programmation, boutons, gestes, inclinaison, tactile |
| Statistiques de lecture (suivi, seuil d'inactivité), comportement de synchro | Mise en veille, nom de l'appareil, puissance Wi-Fi, journal de diagnostic |

Jamais envoyés : mots de passe, clés et secrets (`boPassword`, `koPassword`,
`boCfClientSecret`, identifiants Wi-Fi), étalonnage VCOM.

### En attendant

La sauvegarde et la restauration locales des réglages (fichier sur la carte ou via le
portail web) sont prévues au lot 5 (gestion du firmware), qui couvre la sauvegarde des
réglages. Le firmware ne crée pas d'appel vers une route qui n'existe pas.

## Langues

Toutes les chaînes des lots 1, 2a, 2b et 2c existent en anglais et en français, les deux
langues d'interface retenues (mainteneur, 11 décembre 2026). Le portail web n'a pas de mécanisme de traduction : sa carte
Diagnostics reste en anglais, comme le reste du portail.
