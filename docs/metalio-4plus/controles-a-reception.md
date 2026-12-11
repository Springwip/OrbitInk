# Contrôles à réception du Metalio E-Ink 4 Plus

À dérouler dans l'ordre. Ne passez pas à une étape tant que la précédente n'est pas validée.

## Avant toute installation

1. Allumer l'appareil sur son firmware d'origine. Noter la version affichée et prendre en photo l'écran d'accueil.
2. Vérifier que la recharge USB-C fonctionne et que la batterie se charge.
3. Brancher en USB sur le Mac et relever le nom du port série (`ls /dev/cu.usbmodem*`).
4. Trouver la combinaison du mode téléchargement : BOOT maintenu à la mise sous tension, à confirmer.
5. **Faire la sauvegarde intégrale de la flash** ([procédure](installation-restauration.md#1-sauvegarde-intégrale-du-firmware-dorigine-obligatoire))
   et vérifier sa somme SHA-256.
6. Lire l'identité de la puce : `esptool --chip esp32s31 flash-id`. Noter la taille de flash (16 Mo attendus) et la
   présence de la PSRAM.
7. Tester une fois la restauration (réécrire la sauvegarde), avant même d'installer OrbitInk.

## Premier démarrage d'OrbitInk (quand le pilote d'écran sera prêt)

Garder le moniteur série ouvert (`pio device monitor -b 115200`) et relever les journaux.

| Contrôle | Attendu |
| --- | --- |
| Démarrage | journaux sans `abort` ni redémarrage en boucle |
| Écran | image nette, sans bandes ni fantômes, plein écran 1216×684 |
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
