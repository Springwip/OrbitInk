# Feuille de route du Metalio E-Ink 4 Plus

Priorités du projet, dans l'ordre : stabilité, synchronisation BookOrbit, statistiques, confort de lecture,
performances, autonomie, interface, capacités de l'appareil, maintenance.

## Étape 1 — Sans l'appareil (en cours)

- ✅ Build ESP32-S31 / ESP-IDF 6.1, binaires séparés, sans régression EEGO A4.
- ✅ Simulateur 1216×684 et galerie de captures produite par le vrai moteur de rendu.
- ✅ Interface redimensionnée pour 297 ppi : accueil BookOrbit, thèmes, listes, menus, réglages.
- ✅ Build GitHub Actions de la bêta.
- ✅ Profil de carte 4 Plus dans le SDK FreeInk (patch `0002`) et pilote d'écran EPDiy + TPS65185 du fabricant,
  compilés et liés, jamais essayés.
- ✅ Galerie des écrans BookOrbit connectés, du lecteur et du dictionnaire, capturée au simulateur en local le
  11 décembre 2026, avant l'interface R3. Cette galerie et son script (`scripts/metalio_readme_gallery.py`) sont
  conservés par le tag `archive/beta` (commit b22ec18 de la 0.1.0-beta.1) ; les captures actuelles sont celles de l'interface R3 du README.
- ⬜ Une galerie Metalio produite par la CI (serveur BookOrbit de test).

## Étape 2 — Appareil reçu (début 2027)

- Sauvegarde de la flash et contrôles de la [liste de réception](controles-a-reception.md).
- Mise au point du pilote d'écran : formes d'onde, rafraîchissement partiel, niveaux de gris.
- Lecture du VCOM calibré dans la puce Bluetooth par le firmware lui-même, pour se passer du réglage au build.
- Raccordement du tactile, des boutons, de la carte SD, de l'éclairage, de la jauge, de l'horloge et de
  l'accéléromètre.
- Mesures de mémoire, de vitesse et de consommation en veille.

## Étape 3 — Version alpha du 4 Plus

- Synchronisation BookOrbit et statistiques validées sur l'appareil.
- Lecture sur plusieurs jours sans incident.
- Correctifs du SDK proposés en amont ou intégrés au sous-module.
- Version stable du 4 Plus uniquement avec l'accord du mainteneur.

## Plus tard

- Clé USB par le port USB haute vitesse.
- Lecteur de livres audio natif relié à BookOrbit, avec une progression compatible avec l'application iOS. Il ne
  s'agit pas de synthèse vocale : pas de TTS ni de serveur Kokoro.
- Rotation automatique et retour haptique.
