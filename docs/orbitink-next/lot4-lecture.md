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

## 4b — Minuteur de veille

Statut : Implémenté · Tests automatiques (catalogue du menu) · Simulateur. Appareil : à
valider.

Menu du lecteur EPUB, onglet « … » : **Minuteur de veille**, choix Désactivé, 15, 30,
45, 60 ou 90 min, ou **Fin du chapitre**. La ligne affiche le temps restant
(« encore 24 min »). À l'échéance, ou en tournant la dernière page d'un chapitre, la
liseuse se met en veille comme après le délai d'inactivité : position enregistrée, écran
de veille, synchro à la veille si elle est activée. Le minuteur vit en RAM seulement :
une mise en veille ou un redémarrage l'éteint ; un téléchargement ou une synchro en
cours passe d'abord (le minuteur attend la fin, comme la veille automatique).

Code : `src/util/SleepTimer.{h,cpp}` (état atomique, aucun stockage), vérification dans
la boucle principale juste avant celle de la veille automatique, signal de fin de
chapitre au passage d'une section à la suivante dans `EpubReaderActivity`, ligne du menu
dans `EpubReaderDrawerActivity`. Le test natif du catalogue du menu
(`test/reader_drawer_model`) est mis à jour pour la nouvelle ligne.

Mesures : image EEGO A4 6 065 296 o (+1 296 o par rapport au lot 4a), RAM statique +16 o.

Tests : simulateur EEGO A4 : choix « Fin du chapitre », fermeture du menu, page suivante
depuis la couverture → « Sleep timer fired », sortie du lecteur, écran de veille.
Capture : `docs/orbitink-next/images/sim-a4-sleep-timer.png`.

À valider sur l'appareil : un minuteur de 15 min ; la reprise au début du chapitre
suivant au réveil ; aucun déclenchement pendant une synchro.

Limites : « Fin du chapitre » suit les sections de l'EPUB (un fichier de l'EPUB peut
regrouper ou couper des chapitres) ; lecteurs XTC et TXT : minutes seulement (le menu
n'existe que dans le lecteur EPUB).

## Suite du lot

| Fonction | Statut | Remarque |
| --- | --- | --- |
| Progression et annulation de l'indexation du dictionnaire, indexation à l'installation | Planifié | sur le code corrigé de `main` (PR #5), après la fusion de `beta` dans cette branche ; comportement validé du dictionnaire inchangé |
| Bilan de session | Planifié | `ReadingSessionStats` calcule déjà les données |
| Profils de lecture nommés | Planifié | surcharges par livre existantes |
