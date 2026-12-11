# Metalio E-Ink 4 Plus — branche bêta

> **Statut : jamais essayé sur l'appareil.** Le firmware compile pour l'ESP32-S31, avec un profil de carte 4 Plus
> et un pilote d'écran EPDiy, mais rien n'a tourné sur un vrai Metalio. La première installation sera un essai :
> faites d'abord la sauvegarde intégrale (voir [Installation et restauration](installation-restauration.md)).

Cette branche (`beta`) prépare la prise en charge du Metalio E-Ink 4 Plus dans OrbitInk, à côté de l'EEGO Reader A4.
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

Le workflow GitHub Actions **Beta build** (`.github/workflows/beta.yml`) construit les deux firmwares et la galerie
de captures à chaque push sur `beta`. Les binaires sont des builds de test : aucun jeton OTA n'y est intégré.

Galerie en local :

```sh
pio run -e metalio-4plus-simulator
python3 scripts/simulator_gallery.py   # captures dans .pio/gallery/
python3 scripts/metalio_readme_gallery.py   # galerie du README, avec un serveur BookOrbit jetable (Docker)
```
