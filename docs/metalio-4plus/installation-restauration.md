# Installation et restauration

> Tant que le pilote d'écran n'est pas terminé, **n'installez pas** la bêta sur le 4 Plus. Cette page décrit la
> procédure prévue, à suivre une fois la bêta utilisable.

## 1. Sauvegarde intégrale du firmware d'origine (obligatoire)

Le fabricant ne publie ni binaire ni procédure de restauration. Sa mémoire flash de 16 Mo contient aussi des
partitions propres à son firmware : `model`, `resources` et `font_data`. Installer OrbitInk les écrase. La seule
façon fiable de revenir en arrière est donc une copie complète de la flash, faite **avant** toute installation.

1. Installez esptool 5 ou plus récent (prise en charge de l'ESP32-S31) : `pip install -U esptool`.
2. Branchez l'appareil en USB-C. Le port série USB/JTAG de l'S31 apparaît, par exemple `/dev/cu.usbmodem*` sur
   macOS.
   - Si le port n'apparaît pas, passez en mode téléchargement : maintenez BOOT (GPIO61) pendant la mise sous tension.
     Cette combinaison est à confirmer à réception.
   - Si le disque virtuel « Metalio Ink SD » est monté, éjectez-le d'abord.
3. Lisez toute la flash :

   ```sh
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX read-flash 0 0x1000000 metalio-origine-16Mo.bin
   ```

4. Rangez ce fichier en deux endroits, par exemple sur le Mac et dans le cloud. Notez sa somme SHA-256
   (`shasum -a 256 metalio-origine-16Mo.bin`).

## 2. Installation de la bêta OrbitInk

1. Téléchargez l'artefact `orbitink-metalio_eink4plus-beta-<commit>` depuis le workflow **Beta build** de la branche
   `beta`.
2. Première installation, par câble :

   ```sh
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX write-flash 0x0 orbitink-metalio_eink4plus-beta-<commit>.factory.bin
   ```

   L'image `factory` regroupe chargeur, table de partitions et application. Les mises à jour suivantes passeront par
   Réglages > Système > Mise à jour depuis la carte SD.
3. Préparez la carte microSD comme pour l'EEGO A4 (dossier `/books`). Les données OrbitInk vivent dans
   `.crosspoint/` sur la carte.

## 3. Restauration du firmware d'origine

```sh
esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX write-flash 0 metalio-origine-16Mo.bin
```

Après le redémarrage, l'appareil doit retrouver son interface d'origine. En dernier recours, sans sauvegarde : le
projet du fabricant se compile avec ESP-IDF 6.1 (`idf.py build`, puis `./merge_firmware.sh`), mais la fidélité de
cette image à celle d'usine n'est pas garantie.

## EEGO Reader A4

Rien ne change : même procédure qu'aujourd'hui, avec le binaire `orbitink-eego_a4-beta-<commit>` si vous voulez
tester la bêta. Les adaptations d'interface du 4 Plus sont neutres sur l'EEGO : le firmware
EEGO garde exactement les mêmes tailles de sections avant et après ces changements.
