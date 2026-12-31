# Installation et restauration

> La bêta n'a jamais tourné sur un 4 Plus. Le premier essai ne se fait qu'**après** la sauvegarde intégrale
> ci-dessous et sa restauration testée une fois. Cette sauvegarde et sa restauration ont été vérifiées sur un appareil
> réel : flash relue identique à l'octet près, firmware d'origine 2.0.91 fonctionnel ensuite.

## Avant toute installation

À dérouler dans l'ordre. Ne passez pas à une étape tant que la précédente n'est pas validée.

1. Allumer l'appareil sur son firmware d'origine. Noter la version affichée et prendre en photo l'écran d'accueil.
2. Vérifier que la recharge USB-C fonctionne et que la batterie se charge.
3. Identifier la révision matérielle (1.2, 1.3 ou 1.4), par exemple sur la carte ou dans l'écran « À propos » du
   firmware d'origine. Le profil OrbitInk suit la 1.4.
4. Brancher en USB sur le Mac et relever le nom du port série (`ls /dev/cu.usbmodem*`).
5. Trouver la combinaison du mode téléchargement : BOOT maintenu à la mise sous tension, à confirmer.
6. **Faire la sauvegarde intégrale de la flash** ([procédure](#1-sauvegarde-intégrale-du-firmware-dorigine-obligatoire))
   et vérifier sa somme SHA-256.
7. Lire l'identité de la puce : `esptool --chip esp32s31 flash-id`. Noter la taille de flash (16 Mo attendus) et la
   présence de la PSRAM.
8. Relever le VCOM calibré et l'identifiant de dalle avec `metalio-probe`
   ([procédure](#1-sauvegarde-intégrale-du-firmware-dorigine-obligatoire), étape 5).
   Il n'est pas dans la sauvegarde de la flash.
9. Sauvegarder aussi la NVS seule : lire la table des partitions d'origine
   (`esptool --chip esp32s31 --port … read-flash 0x8000 0xC00 table-origine.bin`, puis
   `python -m esptool.gen_esp32part table-origine.bin` ou `gen_esp32part.py`), puis la partition `nvs` à son
   adresse et sa taille. Un ancien essai de CrossMux a abîmé les métadonnées NVS ; avec ce fichier, on la remet seule.
10. Tester une fois la restauration (réécrire la sauvegarde puis `verify-flash`), avant même d'installer OrbitInk.

## 1. Sauvegarde intégrale du firmware d'origine (obligatoire)

Le fabricant ne publie ni binaire ni procédure de restauration. Sa mémoire flash de 16 Mo contient aussi des
partitions propres à son firmware : `model`, `resources` et `font_data`. Installer OrbitInk les écrase. La seule
façon fiable de revenir en arrière est donc une copie complète de la flash, faite **avant** toute installation.

1. Installez esptool 5.7.0 ou plus récent : `pip install -U "esptool>=5.7.0"`. C'est la première version qui identifie
   complètement l'ESP32-S31, avec sa PSRAM et son fabricant.
2. Branchez l'appareil en USB-C. Le port série USB/JTAG de l'S31 apparaît, par exemple `/dev/cu.usbmodem*` sur
   macOS.
   - Si le port n'apparaît pas, passez en mode téléchargement : maintenez BOOT (GPIO61) pendant la mise sous tension.
     Cette combinaison est à confirmer à réception.
   - Si le disque virtuel « Metalio Ink SD » est monté, éjectez-le d'abord.
3. Relevez l'adresse MAC de l'appareil, qui servira à nommer la sauvegarde :

   ```sh
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX read-mac
   ```

4. Lisez toute la flash **deux fois**, dans deux fichiers distincts, puis comparez-les. Une lecture USB peut être
   corrompue sans message d'erreur ; deux lectures identiques écartent ce risque. Mettez la MAC (sans les `:`) et la
   date dans le nom, et ne réutilisez jamais un nom existant : une sauvegarde ne doit jamais en écraser une autre.

   ```sh
   MAC=a1b2c3d4e5f6   # la valeur relevée à l'étape 3
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX read-flash 0 0x1000000 metalio-origine-$MAC-$(date +%F)-lecture1.bin
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX read-flash 0 0x1000000 metalio-origine-$MAC-$(date +%F)-lecture2.bin
   cmp metalio-origine-$MAC-*-lecture1.bin metalio-origine-$MAC-*-lecture2.bin && echo "Lectures identiques"
   ```

   Si `cmp` signale une différence, recommencez avec un autre câble ou un autre port USB. Gardez ensuite une seule
   des deux lectures, renommée `metalio-origine-$MAC-<date>-16Mo.bin`, et passez-la en lecture seule
   (`chmod a-w`).

   Rangez ce fichier en deux endroits, par exemple sur le Mac et dans le cloud. Notez sa somme SHA-256
   (`shasum -a 256 metalio-origine-$MAC-<date>-16Mo.bin`).

5. Relevez le **VCOM calibré** de l'écran, toujours sur le firmware d'origine. Chaque dalle est réglée en usine.
   - Le fabricant range ce réglage dans la puce Bluetooth séparée, pas dans la flash de l'ESP32-S31 : la
     sauvegarde de l'étape 3 ne le contient donc pas.
   - L'outil `metalio-probe` (étiquette `archive/tools-metalio-probe` du dépôt) le demande au firmware d'origine par la requête de
     lecture `@VCOM panel.get`. Notez la valeur en mV et l'identifiant de dalle.
   - Certains exemplaires n'ont pas de valeur d'usine lisible. Le firmware d'origine prend alors 1200 mV, comme
     OrbitInk. Si votre valeur est différente, signalez-la : OrbitInk ne sait pas encore la reprendre.

## 2. Installation de la bêta OrbitInk

1. Téléchargez l'artefact `orbitink-metalio_eink4plus-test-<commit>` depuis le workflow **Metalio 4 Plus build and
   gallery** de la branche `develop`.
2. Première installation, par câble :

   ```sh
   esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX write-flash 0x0 orbitink-metalio_eink4plus-test-<commit>.factory.bin
   ```

   L'image `factory` regroupe chargeur, table de partitions et application. Elle s'écrit à `0x0`, car elle contient
   déjà le décalage propre à l'ESP32-S31 :

   | Contenu | Adresse en flash |
   | --- | --- |
   | Deux secteurs réservés (vides) | `0x0` à `0x1FFF` |
   | Chargeur (bootloader) | `0x2000` |
   | Table de partitions | `0x8000` |
   | Application OrbitInk | `0x10000` |

   Ce workflow vérifie à chaque fois que le chargeur est bien à `0x2000` dans l'image. Pour écrire les fichiers
   séparément, utilisez ces mêmes adresses, jamais `0x0` ou `0x1000` pour le chargeur comme sur d'autres puces ESP32.
   Écrivez alors la table des partitions **en dernier**, après l'application et le chargeur : une coupure en cours
   d'écriture laisse ainsi l'ancienne table, cohérente avec la sauvegarde, au lieu d'une table qui pointe vers une
   application absente (méthode reprise de CrossMux, projet sous licence MIT).
   Les mises à jour suivantes passeront par Réglages > Système > Mise à jour depuis la carte SD.
   **Exception : une nouvelle table de partitions impose toujours une installation complète par câble**, comme
   ci-dessus. Une mise à jour par la carte SD ou par le Wi-Fi n'écrit que l'application : elle ne change jamais la
   table, et une application prévue pour une autre table peut ne pas démarrer (constats de CrossPink et CrossMux).
   Les notes de version disent quand c'est le cas.
   L'image `factory` remet aussi à zéro les réglages internes (NVS) et le choix de la partition de démarrage. Seule
   la restauration de la sauvegarde complète ramène ceux du firmware d'origine.
3. Au premier démarrage, le journal doit contenir `VCOM -1200 mV` et aucune ligne `line stream fault` ou
   `panel power failed`. Un contraste médiocre ou des fantômes marqués sont à signaler avant d'aller plus loin.
4. Préparez la carte microSD comme pour l'EEGO A4 (dossier `/books`). Les données OrbitInk vivent dans
   `.orbitink/` sur la carte.

## 3. Restauration du firmware d'origine

```sh
esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX write-flash 0 metalio-origine-<MAC>-<date>-16Mo.bin
esptool --chip esp32s31 --port /dev/cu.usbmodemXXXX verify-flash 0 metalio-origine-<MAC>-<date>-16Mo.bin
```

Cette image commence à `0x0` et couvre toute la flash, chargeur à `0x2000` compris. Elle s'écrit donc telle quelle.
La seconde commande relit la flash et la compare au fichier : ne débranchez l'appareil qu'après son « Verify OK ».
Vérifiez que la MAC du nom de fichier est bien celle de l'appareil (`read-mac`) : la sauvegarde d'un autre
exemplaire n'est pas la bonne. OrbitInk n'écrit rien dans la puce Bluetooth : le VCOM calibré y est resté et le
firmware d'origine le retrouve.

Après le redémarrage, l'appareil doit retrouver son interface d'origine. En dernier recours, sans sauvegarde : le
projet du fabricant se compile avec ESP-IDF 6.1 (`idf.py build`, puis `./merge_firmware.sh`), mais la fidélité de
cette image à celle d'usine n'est pas garantie.

## EEGO Reader A4

Rien ne change : même procédure qu'aujourd'hui, avec le binaire de la release (bêta ou stable) que vous voulez
tester. Les adaptations d'interface du 4 Plus sont neutres sur l'EEGO : le firmware
EEGO garde exactement les mêmes tailles de sections avant et après ces changements.
