# Lot 4 — Reading Experience

Branche `develop/orbitink-next`. Statuts : Planifié, En développement, Implémenté, Tests
automatiques, Simulateur, Appareil, Dans main, Publié.

## 4a — Tome suivant de la série en fin de livre

Statut : Implémenté · Simulateur. Appareil : à valider.

L'écran de fin de livre proposait déjà les livres suivants du même dossier (ordre des
noms de fichiers). Il propose désormais en premier **Suite de la série : <titre>**, le
tome suivant de la même série présent sur la carte, quel que soit son dossier.

Source : l'index de la Bibliothèque (`/.crosspoint/library.idx`), qui garde pour chaque
livre la série et la position lues dans les métadonnées EPUB (`calibre:series` /
`calibre:series_index`, ou `belongs-to-collection` / `group-position` en EPUB 3) quand
l'option « métadonnées » de la Bibliothèque est active (par défaut). Le tome retenu est
celui de même nom de série dont la position est la plus petite après celle du livre
terminé. L'index est lu tel que la Bibliothèque l'a laissé, même s'il doit être
rafraîchi ; le chemin trouvé est vérifié sur la carte avant d'être proposé. Sans série,
sans index ou sans tome suivant sur la carte, l'écran reste celui d'avant.

Code : `NextBookFinder::findNextInSeries()` (deux passes sur les enregistrements de
l'index, rien de gardé), `EndOfBookOptions` (les suggestions sont maintenant des chemins
complets). Une chaîne : `STR_NEXT_IN_SERIES_FORMAT` (anglais, français).

Mesures : image EEGO A4 6 064 000 o (+1 232 o par rapport au lot 3a), RAM statique +8 o.
Temps : deux lectures de l'index à la fin du livre, sur la tâche de rendu, comme la
recherche existante dans le dossier.

Tests : simulateur EEGO A4 avec trois EPUB d'une même série (tomes 1 et 3 dans un
dossier, tome 2 dans un autre) : fin du tome 1 → « Suite de la série : La Saga, tome 2 »
puis « Tome 3 » (dossier) ; Valider ouvre le tome 2 ; fin du tome 3 → écran de fin
simple. Capture : `docs/orbitink-next/images/sim-a4-next-in-series.png`.

À valider sur l'appareil : une vraie série téléchargée depuis BookOrbit (le serveur écrit
les métadonnées de série dans l'EPUB ?), durée avec une bibliothèque de plusieurs
centaines de livres.

Limites : seulement les tomes déjà sur la carte ; un tome absent n'est pas encore
proposé au téléchargement depuis BookOrbit (piste : lien vers la série dans le catalogue,
le détail du livre BookOrbit donnant `seriesId` et `seriesIndex`).

## Suite du lot

| Fonction | Statut | Remarque |
| --- | --- | --- |
| Progression et annulation de l'indexation du dictionnaire, indexation à l'installation | Planifié | sur le code corrigé de `main` (PR #5), après la fusion de `beta` dans cette branche ; comportement validé du dictionnaire inchangé |
| Minuteur de lecture, veille en fin de chapitre | Planifié | |
| Bilan de session | Planifié | `ReadingSessionStats` calcule déjà les données |
| Profils de lecture nommés | Planifié | surcharges par livre existantes |
