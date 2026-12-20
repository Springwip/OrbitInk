# Limites connues

## Bloquant

- **Pilote d'écran jamais essayé.** Le build `metalio_eink4plus` utilise maintenant le profil de carte 4 Plus et
  le pilote EPDiy du fabricant (`lib/EpdiyMetalio`, LGPL-3.0). L'adaptateur est dans
  `src/platform/metalio/EpdiyPanelDriver.cpp`. Il compile et il est lié au firmware, mais il n'a jamais tourné.
  - Le pilote affiche en noir et blanc uniquement. Les modes de rafraîchissement sont provisoires : GC16 en
    complet, DU en partiel.
  - Les niveaux de gris des images et l'anticrénelage du texte ne sont pas encore branchés.
- **Brochage non confirmé, et variable selon la révision.** Les broches viennent du projet du fabricant
  (CloudZao/Metalio-E-INK4-Plus) et non d'un schéma officiel. Le fabricant distingue les révisions matérielles 1.2,
  1.3 et 1.4 : par exemple XSTL est sur GPIO4 en 1.3/1.4 et MODE sur GPIO19 en 1.4. Le profil suit la 1.4. La
  révision de l'appareil reçu doit être identifiée avant le premier essai.
- **VCOM générique par défaut.** Le VCOM calibré de chaque dalle est rangé dans la puce Bluetooth, que le firmware
  ne sait pas encore lire. Sans réglage au build (`ORBITINK_METALIO_VCOM_MV`), le pilote applique la valeur
  générique du fabricant, 1200 mV. Le contraste et les fantômes peuvent en souffrir.
- **Bus I²C partagé.** L'alimentation de l'écran (TPS65185 et son expandeur) partage les broches SDA0/SCL1 avec le
  tactile, l'horloge, la jauge et l'accéléromètre. La bibliothèque d'écran réutilise le bus ouvert par le firmware
  et le même verrou. C'est le point le plus délicat à valider sur l'appareil.

## Désactivé ou absent

- **Clé USB (USB Drive)** : désactivée. Le port USB 2.0 haute vitesse de l'ESP32-S31 demande un portage de
  `UsbMassStorage`.
- **Mise en veille profonde** : la mise en attente individuelle des broches n'existe pas sur l'S31. Une isolation de
  remplacement est compilée (`src/platform/Esp32S31SleepCompat.cpp`), mais la consommation en veille n'a jamais été
  mesurée.
- **Éclairage chaud/froid, jauge BQ27220, horloge PCF8563, accéléromètre, tactile FT6336U** : déclarés dans le
  profil de carte avec les broches du fabricant. Jamais essayés ; le sens des axes du tactile est à confirmer.
- **Vibreur et extinction par le bouton d'alimentation** : les commandes de l'expandeur existent dans le profil,
  mais le firmware ne les utilise pas encore.
- **Réveil par le bouton d'alimentation** : ce bouton passe par l'expandeur I²C et non par une broche directe. Le
  réveil depuis la veille profonde reste à concevoir.
- **Lecture audio** : hors périmètre de cette bêta (voir les fiches « Metalio » du [projet GitHub](https://github.com/users/Springwip/projects/1)).
- **Carte SD en 1 bit à 20 MHz** : choisi avant le premier essai (patch SDK 0002), car les écritures en 4 bits
  ont échoué sur ce modèle chez CrossMux (projet sous licence MIT). Le débit sera plus bas qu'en 4 bits ; il sera
  mesuré à réception.
- **Wi-Fi limité à 802.11 b/g/n et à 15 dBm** (`src/platform/metalio/WifiPolicy.cpp`), sans économie modem :
  réglage du firmware d'origine repris par CrossMux, après des connexions instables en 802.11ax notées sur ce
  modèle. Jamais essayé sur l'appareil.
- **Éclairage plafonné à 10 % du rapport cyclique** : valeur appliquée par CrossMux, à relire dans le firmware du
  fabricant (`plus_hal.cc`).
- **Veille légère** : jamais utilisée, et elle ne doit pas l'être sur l'ESP32-S31 sans correctif de l'ESP-IDF.
  Sur l'ESP-IDF 6.1 de pioarduino, les tampons de la dalle en PSRAM reviennent corrompus après une veille légère
  (mesure de la branche FreeInk S31, reprise par CrossMux, projet sous licence MIT). OrbitInk ne fait que la veille
  profonde : aucun appel à la veille légère dans le firmware ni dans le SDK (vérifié le 15/12/2026).
- **Tactile absent au démarrage** : si le contrôleur ne répond pas sur le bus I²C, le démarrage le cherche une
  seconde fois, puis affiche « Écran tactile non détecté » ; les boutons restent utilisables jusqu'au redémarrage
  suivant. La détection réelle du FT6336U (patch SDK 0004) n'a jamais tourné sur l'appareil.
- **Deux doigts côte à côte = un seul toucher** : le FT6336U confond deux doigts très proches et les rapporte comme
  un toucher unique (constat de CrossPink et CrossMux, projet sous licence MIT). OrbitInk n'utilise aucun geste à
  deux doigts ; un pincement ou deux tapes simultanées ne sont donc pas à attendre de la 4 Plus.

## Interface

- Toute l'interface est agrandie d'environ 1,37× pour 297 ppi : polices UI, marges, lignes de liste, en-têtes,
  fenêtres et clavier. Le rendu n'a été vérifié qu'au simulateur.
- Les couvertures de l'accueil du thème Minimal gardent leur taille d'origine, car elle est liée aux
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
