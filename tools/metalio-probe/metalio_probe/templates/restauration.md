# Restauration du firmware constructeur — Metalio E-Ink 4 Plus

> **metalio-probe n'exécute jamais cette procédure.** Elle est à dérouler à la main,
> seulement si l'appareil doit retrouver son état d'usine. Elle **écrit** toute la
> flash : c'est une opération irréversible pour le contenu actuel de l'appareil.

Sauvegarde de référence : `{dump_name}`
Taille : {dump_size} octets · SHA-256 : `{dump_sha256}`
Extraite le {date} depuis la puce `{chip_description}`.

## Conditions préalables (toutes obligatoires)

1. Les deux extractions étaient identiques (rapport : « Extractions identiques : oui »).
2. Le contrôle des empreintes réussit, depuis le dossier `brut/` :

   ```sh
   cd "{raw_dir}"
   shasum -a 256 -c SHA256SUMS
   ```

3. Secure Boot inactif : **{secure_boot}**. Chiffrement de la flash : **{flash_encryption}**.
   Si l'un des deux est actif, une restauration n'est possible que sur cette même puce, et seulement
   avec l'image telle qu'extraite. Ne pas aller plus loin sans analyse.
4. La batterie est chargée et le câble USB-C est branché directement au Mac.
5. Le disque virtuel « Metalio Ink SD » éventuel est éjecté, aucun moniteur série n'est ouvert.

## Commande

Avec esptool 5.7.0 ou plus récent (celui de l'environnement isolé de l'outil convient :
`.venv/bin/esptool`) :

```sh
esptool --chip esp32s31 --port {port} --before default-reset --after hard-reset \
  write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 "{raw_dir}/{dump_name}"
```

Si la puce ne répond pas, passer en mode téléchargement (BOOT maintenu pendant la mise sous tension)
et remplacer `--before default-reset` par `--before no-reset`.

## Contrôle après restauration

1. L'appareil redémarre sur l'interface d'origine.
2. Relire la flash avec metalio-probe et comparer l'empreinte SHA-256 à `{dump_sha256}`.
   Des différences limitées aux partitions `nvs`, `otadata` ou `coredump` sont normales si le firmware
   a déjà redémarré ; toute autre différence doit être analysée.
3. Vérifier dans Réglages > Écran que la calibration VCOM est toujours là : elle est stockée dans la puce
   Bluetooth, pas dans la flash, et n'est donc ni sauvegardée ni restaurée par cette procédure.

## Ce que cette sauvegarde ne contient pas

- La calibration VCOM et la mémoire de la puce Bluetooth séparée (« ble_chip »).
- Les eFuses (gravés dans la puce, inchangés par une écriture de flash).
- Le contenu de la carte microSD.
