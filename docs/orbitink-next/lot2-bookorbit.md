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

## 2b à 2d — à venir

| Fonction | Statut | Remarque |
| --- | --- | --- |
| Historique de synchro sur l'appareil | Planifié | `sync.log` existe ; le lot 1 en montre déjà la dernière ligne |
| Continuité de lecture | Planifié | ouvrir à la position distante un livre lu ailleurs |
| Paramètres dans le nuage | Planifié | demande un endpoint de stockage de paramètres d'appareil que BookOrbit n'a pas (besoin serveur documenté dans la feuille de route) |
