# Limites connues

## Bloquant

- **Écran non piloté.** Le build `metalio_eink4plus` s'appuie provisoirement sur le profil SDK du Metalio E-Ink 4
  (contrôleur SSD1677 en SPI). Le 4 Plus utilise une dalle ED047TC2 en bus parallèle 8 bits via EPDiy et un PMIC
  TPS65185. Tant que le pilote EPDiy et le profil de carte 4 Plus ne sont pas en place, l'appareil n'affichera rien.
- **Brochage non confirmé.** Les broches viennent du projet du fabricant (CloudZao/Metalio-E-INK4-Plus) et non d'un
  schéma officiel. Elles devront être vérifiées sur l'appareil.

## Désactivé ou absent

- **Clé USB (USB Drive)** : désactivée. Le port USB 2.0 haute vitesse de l'ESP32-S31 demande un portage de
  `UsbMassStorage`.
- **Mise en veille profonde** : la mise en attente individuelle des broches n'existe pas sur l'S31. Une isolation de
  remplacement est compilée (`src/platform/Esp32S31SleepCompat.cpp`), mais la consommation en veille n'a jamais été
  mesurée.
- **Éclairage chaud/froid, jauge BQ27220, horloge PCF8563, accéléromètre, vibreur** : décrits par le fabricant, pas
  encore raccordés au HAL d'OrbitInk pour le 4 Plus.
- **Tactile FT6336U** : la capacité tactile est activée dans le build, mais les broches du 4 Plus (INT sur GPIO5,
  adresse 0x38) restent à confirmer dans le profil de carte.
- **Lecture audio** : hors périmètre de cette bêta (voir la feuille de route).

## Interface

- Toute l'interface est agrandie d'environ 1,37× pour 297 ppi : polices UI, marges, lignes de liste, en-têtes,
  fenêtres et clavier. Le rendu n'a été vérifié qu'au simulateur.
- Les couvertures de l'accueil des thèmes Minimal et Dashboard gardent leur taille d'origine, car elle est liée aux
  vignettes en cache. L'accueil BookOrbit n'est pas concerné.
- Quelques icônes FreeInkUI (menu Transferts) restent à leur taille d'origine et paraissent petites.
- Les écrans qui ont besoin d'un serveur BookOrbit (bibliothèque distante, synchronisation) ne sont pas encore dans
  la galerie.

## Chaîne de build

- L'ESP32-S31 exige ESP-IDF 6.1 (mbedTLS 4, GCC 15). Trois adaptations sont appliquées au build et ne touchent pas
  l'EEGO A4 :
  - des en-têtes de compatibilité mbedTLS (`compat/idf6/`) ;
  - un correctif du SDK FreeInk, appliqué à la compilation (`patches/freeink-sdk/`) ;
  - la compilation du C en `gnu17` (`scripts/c_std_gnu17.py`).
- Le correctif SDK devra être proposé en amont ou intégré au sous-module avant une version stable.

## Place en flash

L'application du 4 Plus occupe 92,3 % de sa partition, avec environ 492 Ko de marge. Les polices UI agrandies en
consomment une partie. À surveiller quand le pilote EPDiy s'ajoutera.
