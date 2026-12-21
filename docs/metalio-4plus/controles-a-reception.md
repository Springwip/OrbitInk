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
9. Sauvegarder aussi la NVS seule : lire la table des partitions d'origine
   (`esptool --chip esp32s31 --port … read-flash 0x8000 0xC00 table-origine.bin`, puis
   `python -m esptool.gen_esp32part table-origine.bin` ou `gen_esp32part.py`), puis la partition `nvs` à son
   adresse et sa taille. Un ancien essai de CrossMux a abîmé les métadonnées NVS ; avec ce fichier, on la remet seule.
10. Tester une fois la restauration (réécrire la sauvegarde puis `verify-flash`), avant même d'installer OrbitInk.

## Premier démarrage d'OrbitInk

Garder le moniteur série ouvert (`pio device monitor -b 115200`) et relever les journaux.

| Contrôle | Attendu |
| --- | --- |
| Démarrage | journaux sans `abort` ni redémarrage en boucle |
| Écran | journal `VCOM -… mV (measured)` proche de la valeur relevée ; aucune erreur `epdiy_drv` ; image nette, sans bandes ni fantômes |
| Bus I²C | aucune erreur I²C pendant qu'on touche l'écran et qu'on tourne les pages (alimentation de l'écran et tactile se partagent le bus) |
| Rafraîchissement | complet et partiel sans artefacts ; noter la durée de chacun |
| Orientation | portrait et paysage cohérents avec le tactile |
| Tactile | taps et balayages aux bons endroits, aux quatre coins |
| Boutons | BOOT et POWER réagissent ; extinction forcée par appui long |
| Carte SD | livres de `/books` listés ; ouverture d'un EPUB avec images |
| Lecture | 50 pages tournées sans erreur ; progression conservée après redémarrage |
| Éclairage | froid et chaud réglables séparément |
| Batterie | pourcentage plausible ; évolution sur une heure de lecture |
| Veille | l'appareil s'éteint sur l'écran de veille, avec et sans USB, et repart d'un appui sur le bouton d'alimentation ; journal sans `Power switch did not answer` ; consommation mesurée sur une nuit |
| Wi-Fi | connexion au réseau domestique |
| BookOrbit | connexion au serveur, synchronisation de la progression et des statistiques avec l'application iOS |
| Mémoire | `ESP.getFreeHeap()`, plus gros bloc libre et PSRAM libre relevés au repos et en lecture |

### Points tirés des retours terrain (bêta.3)

Issus d'un retour sur la Metalio E-Ink 4 (même puce horloge PCF8563 et même bus I²C partagé que la 4 Plus), de
l'étude de Doceink (firmware de la Metalio E-Ink 4) et de CrossMux (projet sous licence MIT). OrbitInk gère déjà
les deux premiers en logiciel ; seul l'appareil dit si le matériel est sain.

| Contrôle | Attendu |
| --- | --- |
| Horloge (drapeau VL de la PCF8563) | Au démarrage, `Boot clocks: … RTC chip …` et non `RTC chip unreadable or its time lost`. Une seule fois au premier démarrage est normal (la puce n'avait pas d'heure). Après la première synchro, `RTC set to … from NTP`. Puis éteindre une nuit : au matin, l'heure de la puce doit être gardée. Si `time lost` revient à chaque démarrage, la pile de sauvegarde ou l'oscillateur de la puce est en cause : OrbitInk n'adopte pas cette heure, mais c'est un défaut matériel à signaler au vendeur. |
| Identifiant de la puce tactile | `[TOUCH] Touch controller answered (chip ID 0x64)` (0x64 = FT6336U). Un autre identifiant est à noter : le vendeur a déjà changé de contrôleur sur la Metalio 4 (CST816S puis CST836U). `detecting it again` puis `answered the second detection` signale un tactile lent à répondre. `Touch screen not detected` affiche un message clair (les boutons restent utilisables), jamais une erreur de carte SD. |
| Démarrages à froid répétés | dix démarrages depuis l'arrêt complet : boutons et tactile présents à chaque fois (un premier accès I²C raté ne doit pas les perdre) |
| Chauffe pendant la lecture | trente minutes de lecture continue, éclairage à mi-course puis au maximum : dos de l'appareil tiède au toucher, aucune perte de réactivité des boutons. Noter la température si un thermomètre est disponible. Une chauffe qui bloque les boutons est un défaut matériel (déjà vu sur la Metalio 4). |
| RAM interne pendant le Wi-Fi | pendant une synchro BookOrbit complète, relever `internal free` et `largest` dans les journaux `[ACT] Network screen …` et `logMemoryStats`. Doceink est tombé à 5 Ko libres sur la Metalio 4, avec un échec d'allocation de la carte SD à la clé. Attendu : jamais sous 20 Ko, aucune erreur SD pendant le Wi-Fi. |
| Module Bluetooth (porte le VCOM) | le VCOM relevé avant l'installation est toujours lu à l'identique par `metalio-probe` après restauration du firmware d'origine. OrbitInk n'envoie aucune commande à ce module. |
| Reprise de la charge | charger à 100 %, laisser branché une heure, débrancher, lire jusqu'à 90 %, rebrancher : la charge doit reprendre. Elle ne doit pas reprendre sans alimentation branchée. |
| **Carte SD en 4 bits (prioritaire)** | copie d'un dossier de 50 livres par le portail puis ouverture de chacun : aucun fichier abîmé. Noter le débit de copie. Les écritures en 4 bits avaient échoué sur ce modèle chez CrossMux ; le SDK FreeInk les indique vérifiées. En cas de fichier abîmé, revenir au mode 1 bit |
| Wi-Fi (b/g/n, 15 dBm, économie modem coupée) | journal `Metalio 4 Plus station policy: b/g/n ok, power save off ok, 15 dBm ok` ; synchro BookOrbit complète réussie. En cas de connexions lentes ou ratées, refaire l'essai à 5 dBm (build de test) et noter les deux résultats |
| Consommation sans économie modem | pendant une synchro BookOrbit complète, mesurer le courant (ou la baisse de batterie) : l'économie modem est coupée sur la 4 Plus. Comparer avec la même synchro sur le firmware d'origine si possible |
| Plafond de l'éclairage (10 %) | la valeur vient de CrossMux ; la relire dans `plus_hal.cc` du fabricant. À 100 % sur le curseur, l'éclairage doit rester lisible et l'appareil ne pas chauffer. Si 10 % est trop faible au regard du firmware d'origine, comparer les deux éclairages au maximum |
| Deux doigts | poser deux doigts côte à côte sur une liste : un seul toucher attendu (limite du FT6336U, voir les limites connues), sans saut ni appui fantôme ailleurs |
| Touches réelles (SIMP-b) | lister chaque touche physique et ce qu'elle envoie, avec la trace détaillée active (`input … press`) : attendu BOOT = Confirm, volume haut/bas = Haut/Bas, POWER, et la touche Home sous l'écran si elle existe. C'est la règle que le simulateur applique dans la fumée tactile (`ORBITINK_SIM_DEVICE_KEYS=metalio-4plus`, reprise du profil 4 Plus du simulateur amont, non vérifié sur l'appareil). Toute différence (touche absente, en plus, ou autre code) est à reporter dans cette règle et dans la fumée |
| NVS après le premier démarrage | après le premier démarrage d'OrbitInk et un redémarrage, les réglages (langue, Wi-Fi) sont toujours là : la NVS n'est pas abîmée |

Chaque résultat va dans le [rapport de tests](rapport-de-tests.md), en séparant ce qui a été vu sur l'appareil.
