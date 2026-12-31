# Metalio E-Ink 4 Plus

Je prépare le portage d'OrbitInk sur la Metalio, en complément de mon EEGO A4. Le firmware ESP32-S31 compile et l'interface fonctionne dans le simulateur, mais je ne l'ai pas encore installé sur la liseuse. La sauvegarde et la restauration du firmware d'origine, elles, ont été vérifiées sur un appareil réel.

**Ne pas installer ce firmware avant d'avoir sauvegardé celui d'origine et vérifié le matériel.**

## Documents utiles

- [Installation et restauration](installation-restauration.md), avec les dix étapes à suivre avant toute installation
- [Compatibilité matérielle](compatibilite-materielle.md)
- [Limites connues](limites-connues.md)
- [Travaux prévus](https://github.com/users/Springwip/projects/1) : fiches « Metalio » du projet GitHub (privé), dont les contrôles à réception

## Compilation

```sh
pio run -e metalio_eink4plus
pio run -e metalio-4plus-simulator
python3 scripts/simulator_gallery.py
```

L'environnement `metalio_eink4plus-diag` ajoute au firmware des écrans de contrôle du matériel, affichés après un démarrage à froid. Il se compile à la main et n'est jamais publié.

Le premier environnement construit le firmware expérimental (Arduino-ESP32 4.0 / ESP-IDF 6.1), le second le simulateur 1216 × 684. Les captures sont dans `.pio/gallery/`.

Le workflow [CI](../../.github/workflows/ci.yml) construit les binaires (artefact du job `build (metalio_eink4plus)`) et le workflow [Metalio](../../.github/workflows/metalio.yml) la galerie sur `develop`. Ce sont des builds de test, sans jeton OTA intégré. L'A4 conserve son propre build.
