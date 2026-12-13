# Metalio E-Ink 4 Plus — prise en charge en développement

> **Statut : jamais essayé sur l'appareil.** Le firmware compile pour l'ESP32-S31, avec un profil de carte 4 Plus
> et un pilote d'écran EPDiy, mais rien n'a tourné sur un vrai Metalio. La première installation sera un essai :
> faites d'abord la sauvegarde intégrale (voir [Installation et restauration](installation-restauration.md)).

OrbitInk prépare sur `develop` la prise en charge du Metalio E-Ink 4 Plus, à côté de l'EEGO Reader A4 (ce travail a commencé sur l'ancienne branche `beta`).
Les deux appareils partagent le même code ; chacun a son propre binaire.

| Document | Contenu |
| --- | --- |
| [Installation et restauration](installation-restauration.md) | Sauvegarder le firmware d'origine, installer, revenir en arrière |
| [Compatibilité matérielle](compatibilite-materielle.md) | Composant par composant : pris en charge, en cours, prévu |
| [Rapport de tests](rapport-de-tests.md) | Ce qui a été vérifié, comment, et ce qui ne peut l'être sans l'appareil |
| [Limites connues](limites-connues.md) | Ce qui ne marche pas encore |
| [Contrôles à réception](controles-a-reception.md) | Liste à dérouler dès l'arrivée de l'appareil |
| [Feuille de route](feuille-de-route.md) | Étapes jusqu'à une version stable |

## Validé en logiciel ou à valider sur l'appareil

Tout ce qui est marqué **logiciel** a été vérifié par compilation, tests natifs ou simulateur. Rien de ce qui est
marqué **appareil** ne peut l'être sans le Metalio entre les mains ; une capture du simulateur n'est jamais une
validation matérielle.

## Builds

| Environnement PlatformIO | Usage |
| --- | --- |
| `metalio_eink4plus` | Firmware ESP32-S31 (pioarduino 61.04.00, Arduino-ESP32 4.0, ESP-IDF 6.1) |
| `metalio-4plus-simulator` | Simulateur à 1216×684, même interface que l'appareil |
| `eego_a4` | EEGO Reader A4, inchangé par ce travail |

Le workflow GitHub Actions **Metalio 4 Plus build and gallery** (`.github/workflows/metalio.yml`, appelé « Beta build »
jusqu'au 13 décembre 2026) construit le firmware Metalio et la galerie de captures à chaque push sur `develop` ;
l'EEGO A4 est construit par `ci.yml`. Les binaires sont des builds de test : aucun jeton OTA n'y est intégré.

Galerie en local :

```sh
pio run -e metalio-4plus-simulator
python3 scripts/simulator_gallery.py   # captures dans .pio/gallery/
```
