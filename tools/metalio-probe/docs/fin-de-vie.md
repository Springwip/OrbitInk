# Fin de vie de l'outil

Après réception de la Metalio E-Ink 4 Plus :

1. **Exécuter l'extraction** : `./metalio-probe` (après une répétition `--simulation`).
2. **Vérifier et sauvegarder** : rapport « Extractions identiques : oui », `shasum -a 256 -c SHA256SUMS` dans
   `brut/`, copie du dossier complet en deux endroits hors de tout dépôt Git.
3. **Analyser** : transmettre `partage/rapport-expurge.md` (et `.json`) pour analyse. Ne jamais transmettre `brut/`.
4. **Comparer aux hypothèses d'OrbitInk** : adresse du bootloader et de l'image factory, taille de flash, PSRAM,
   révision de puce, table des partitions, VCOM et identifiant de dalle, révision de carte (broches XSTL/MODE).
5. **Adapter le firmware sur `develop`**, jamais dans le dossier de l'outil.
6. **Reporter dans la documentation permanente** d'OrbitInk (`docs/metalio-4plus/`) uniquement les connaissances
   techniques utiles, sans donnée personnelle ni binaire.
7. **Archiver localement** l'outil (`git archive`) et la procédure de restauration, avec les sauvegardes.
8. **Retirer le dossier** `tools/metalio-probe/` de `develop` après validation explicite ; l'historique Git le conserve.

Aucun fichier de cet outil n'entre dans un firmware.
