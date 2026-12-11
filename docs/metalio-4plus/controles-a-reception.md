# Contrôles à réception du Metalio E-Ink 4 Plus

À dérouler dans l'ordre. Ne passez pas à une étape tant que la précédente n'est pas validée.

## Avant toute installation

1. Allumer l'appareil sur son firmware d'origine. Noter la version affichée et prendre en photo l'écran d'accueil.
2. Vérifier que la recharge USB-C fonctionne et que la batterie se charge.
3. Identifier la révision matérielle (1.2, 1.3 ou 1.4), par exemple sur la carte ou dans l'écran « À propos » du
   firmware d'origine. Le profil OrbitInk suit la 1.4.
4. Brancher en USB sur le Mac et relever le nom du port série (`ls /dev/cu.usbmodem*`).
5. Trouver la combinaison du mode téléchargement : BOOT maintenu à la mise sous tension, à confirmer.
6. **Faire la sauvegarde intégrale de la flash** ([procédure](installation-restauration.md#1-sauvegarde-intégrale-du-firmware-dorigine-obligatoire))
   et vérifier sa somme SHA-256.
7. Lire l'identité de la puce : `esptool --chip esp32s31 flash-id`. Noter la taille de flash (16 Mo attendus) et la
   présence de la PSRAM.
8. Relever le VCOM calibré et l'identifiant de dalle avec `metalio-probe`
   ([procédure](installation-restauration.md#1-sauvegarde-intégrale-du-firmware-dorigine-obligatoire), étape 5).
   Il n'est pas dans la sauvegarde de la flash.
9. Tester une fois la restauration (réécrire la sauvegarde), avant même d'installer OrbitInk.

## Premier démarrage d'OrbitInk

Garder le moniteur série ouvert (`pio device monitor -b 115200`) et relever les journaux.

| Contrôle | Attendu |
| --- | --- |
| Démarrage | journaux sans `abort` ni redémarrage en boucle |
| Écran | journal `EPDiy DRAM base` puis `ready native=1216x684` ; journal `VCOM ... mV` égal à la valeur relevée ; aucune erreur `EPD` ; image nette, sans bandes ni fantômes |
| Bus I²C | aucune erreur I²C pendant qu'on touche l'écran et qu'on tourne les pages (alimentation de l'écran et tactile se partagent le bus) |
| Rafraîchissement | complet et partiel sans artefacts ; noter la durée de chacun |
| Orientation | portrait et paysage cohérents avec le tactile |
| Tactile | taps et balayages aux bons endroits, aux quatre coins |
| Boutons | BOOT et POWER réagissent ; extinction forcée par appui long |
| Carte SD | livres de `/books` listés ; ouverture d'un EPUB avec images |
| Lecture | 50 pages tournées sans erreur ; progression conservée après redémarrage |
| Éclairage | froid et chaud réglables séparément |
| Batterie | pourcentage plausible ; évolution sur une heure de lecture |
| Veille | entrée et sortie de veille ; consommation mesurée sur une nuit |
| Wi-Fi | connexion au réseau domestique |
| BookOrbit | connexion au serveur, synchronisation de la progression et des statistiques avec l'application iOS |
| Mémoire | `ESP.getFreeHeap()`, plus gros bloc libre et PSRAM libre relevés au repos et en lecture |

Chaque résultat va dans le [rapport de tests](rapport-de-tests.md), en séparant ce qui a été vu sur l'appareil.
