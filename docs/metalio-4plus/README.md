# Metalio E-Ink 4 Plus

Je prépare le portage d'OrbitInk sur la Metalio, en complément de mon EEGO A4. Le firmware ESP32-S31 compile et l'interface fonctionne dans le simulateur, mais je n'ai pas encore pu l'essayer sur la liseuse.

**Ne pas installer ce firmware avant d'avoir sauvegardé celui d'origine et vérifié le matériel.**

## Documents utiles

- [Installation et restauration](installation-restauration.md)
- [Compatibilité matérielle](compatibilite-materielle.md)
- [Tests et limites](rapport-de-tests.md) / [limites connues](limites-connues.md)
- [Contrôles à réception](controles-a-reception.md)
- [Travaux prévus](https://github.com/users/Springwip/projects/1) : fiches « Metalio » du projet GitHub (privé)

## Compilation

```sh
pio run -e metalio_eink4plus
pio run -e metalio-4plus-simulator
python3 scripts/simulator_gallery.py
```

Le premier environnement construit le firmware expérimental (Arduino-ESP32 4.0 / ESP-IDF 6.1), le second le simulateur 1216 × 684. Les captures sont dans `.pio/gallery/`.

Le workflow [CI](../../.github/workflows/ci.yml) construit les binaires (artefact du job `build (metalio_eink4plus)`) et le workflow [Metalio](../../.github/workflows/metalio.yml) la galerie sur `develop`. Ce sont des builds de test, sans jeton OTA intégré. L'A4 conserve son propre build.
