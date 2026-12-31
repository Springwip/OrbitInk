# Limites connues

## À valider avant une version stable

Premiers essais sur un exemplaire réel le 31 décembre 2026 : la liseuse démarre, la PSRAM, la microSD, le tactile et
les composants I²C répondent, le Wi-Fi se connecte. Les corrections qui ont suivi sont testées sur ordinateur, sauf
mention contraire.

- **Écran.** Le build `metalio_eink4plus` utilise le pilote `EpdiyDriver` du SDK FreeInk (dae6a49), sur la bibliothèque
  EPDiy (LGPL-3.0, sous-module du SDK), avec des patchs (`patches/freeink-sdk/`).
  - Qualité des gris et des noirs, traces et durée des phases : à mesurer avec la mire du build de contrôle. Repli en
    noir et blanc : `PLATFORMIO_BUILD_FLAGS="-DORBITINK_METALIO_GRAYSCALE=0"`.
  - Une image que la dalle n'a pas reçue en entier est comptée, puis redessinée au plus trois fois (patch SDK 0022).
    Les diagnostics donnent le nombre d'échecs et le dernier code d'erreur. Jamais provoqué sur l'appareil.
  - Le processeur doit tourner à 320 MHz pendant l'affichage (`lib/hal/HalPowerManager.cpp`).
- **Touches.** Volume perdait la moitié des appuis et Suivant tous (vu sur l'appareil). Les touches sont maintenant lues
  toutes les 20 ms et leurs appuis gardés pendant un rafraîchissement. À confirmer sur l'appareil.
- **Page suivante préparée d'avance**, après l'onde de la page affichée. Gain et mémoire à mesurer sur l'appareil.
- **Brochage non confirmé, et variable selon la révision.** Les broches viennent du projet du fabricant
  (CloudZao/Metalio-E-INK4-Plus) et non d'un schéma officiel. Le fabricant distingue les révisions matérielles 1.2,
  1.3 et 1.4 : par exemple XSTL est sur GPIO4 en 1.3/1.4 et MODE sur GPIO19 en 1.4. Le profil suit la 1.4. Le
  logiciel ne peut pas lire la révision.
- **VCOM à la valeur du fabricant, 1200 mV.** Le SDK mesurait le VCOM à chaque démarrage et l'appliquait. Cette
  mesure n'a pas de référence : la valeur calibrée en usine, quand elle existe, est dans la puce Bluetooth, et le
  firmware d'origine prend 1200 mV quand elle manque. OrbitInk fait de même (patch SDK 0017). Le build de contrôle
  note la mesure dans son journal sans l'appliquer.
- **Bus I²C partagé.** L'alimentation de l'écran (TPS65185 et son expandeur) partage les broches SDA0/SCL1 avec le
  tactile, l'horloge, la jauge et l'accéléromètre. La bibliothèque d'écran réutilise le bus ouvert par le firmware
  et le même verrou. Il répond sur l'appareil ; reste une longue session.

## Désactivé ou absent

- **Clé USB (USB Drive)** : désactivée. Le port USB 2.0 haute vitesse de l'ESP32-S31 demande un portage de
  `UsbMassStorage`.
- **Veille** : le firmware coupe l'alimentation par l'expandeur, comme le fabricant ; un appui sur le bouton
  d'alimentation redémarre la liseuse. Si la coupure échoue, il passe en veille profonde et se réveille par
  l'interruption de l'expandeur (GPIO2). Ce repli n'a jamais été vérifié, y compris par le SDK.
- **Éclairage chaud/froid, jauge BQ27220, horloge PCF8563, accéléromètre, tactile FT6336U** : déclarés dans le
  profil de carte avec les broches du fabricant. Ils répondent sur l'appareil ; leurs valeurs restent à contrôler.
- **Vibreur** : pris en charge par le SDK, non utilisé par OrbitInk.
- **Lecture audio** : hors périmètre de cette bêta (voir les fiches « Metalio » du [projet GitHub](https://github.com/users/Springwip/projects/1)).
- **Carte SD en 4 bits** : mode du SDK, qui indique l'avoir vérifié sur l'appareil. Les écritures en 4 bits avaient
  échoué sur ce modèle chez CrossMux (projet sous licence MIT), d'où le mode 1 bit à 20 MHz de nos anciens builds.
  La carte tourne à 20 MHz (patch SDK 0013) au lieu des 40 MHz du
  SDK, comme avec le firmware d'origine 2.0.91 (20,00 MHz dans son journal de démarrage). Elle répond
  sur l'appareil ; reste une longue session d'écritures.
- **Bus I²C à 100 kHz** (patch SDK 0016), comme le firmware d'origine, au lieu des 400 kHz du SDK. Matcha avait vu
  la jauge bloquer ce bus à 400 kHz.
- **PSRAM à 200 MHz**, comme le firmware d'origine, au lieu des 250 MHz des bibliothèques Arduino.
- **Écritures en mémoire flash entre deux rafraîchissements.** Une écriture arrête les tâches qui alimentent la dalle
  et couperait l'image en cours. Les réglages, les mises à jour et le cache des polices attendent donc la fin du
  rafraîchissement (patch SDK 0018, `src/platform/metalio/FlashGate.cpp`), dix
  secondes au plus.
- **Port série écouté par un ordinateur.** Arduino 4.0.0 reçoit alors environ 126 000 interruptions par seconde (mesuré
  sur l'appareil), soit la moitié du temps d'un cœur : chaque rafraîchissement s'arrêtait au tiers de l'écran. Elles
  ne passent plus que par instants, cent fois par seconde (`src/platform/metalio/UsbPolling.cpp`).
- **Petits changements en noir et blanc d'abord.** Un appui dans un menu s'affiche en une image rapide, sans ses gris ;
  ils viennent 0,6 s après le dernier appui (patch SDK 0020). EPDiy retient ce que l'image rapide a laissé, noir ou
  blanc : en retenant le gris demandé, il ne le dessinait jamais (couverture à moitié en noir et blanc, vu sur
  l'appareil).
- **Traces après beaucoup d'images rapides.** Après 79 images rapides sans nettoyage, le clavier et des boutons sont
  restés visibles en gris pâle, même après trois rafraîchissements complets (vu sur l'appareil). Les images rapides ne
  renforcent plus le noir déjà noir et renforcent moins le blanc (patch SDK 0021), et les menus font un rafraîchissement
  complet au repos après 15 d'entre elles. Les petites images rapides durent aussi 14 phases au lieu de 8 : 8 poussées
  n'effaçaient pas un noir posé en 16, et les lignes d'un menu restaient sur le suivant. L'effet reste à confirmer sur
  l'appareil.
- **Écran de veille en deux passages.** En un seul rafraîchissement complet, le dernier écran se devinait sur le fond
  noir (vu sur l'appareil). La dalle passe maintenant toute au blanc avant l'image, comme pour les nettoyages au repos
  (patch SDK 0020). L'effet reste à confirmer sur l'appareil.
- **Wi-Fi limité à 802.11 b/g/n** (`src/platform/metalio/WifiPolicy.cpp`) **et à 12 dBm** (patch SDK 0019), sans
  économie modem : la puissance est celle du firmware d'origine, le mode 802.11 est repris de CrossMux, après des
  connexions instables en 802.11ax notées sur ce modèle. La connexion marche sur l'appareil ; reste une synchronisation
  complète.
- **Éclairage plafonné à 10 % du rapport cyclique** par canal : limite du fabricant, appliquée par le SDK.
- **Veille légère** : jamais utilisée. Sur l'ESP-IDF 6.1, les tampons de la dalle en PSRAM revenaient corrompus après
  une veille légère (mesure de la branche FreeInk S31, reprise par CrossMux, projet sous licence MIT). L'ESP-IDF 6.1.1
  du build contient les deux corrections dont le fabricant se sert en veille, mais un arrêt en veille légère reste
  signalé sur cette version. Elle demande un essai séparé, avec contrôle de la PSRAM, avant tout usage.
- **Tactile absent au démarrage** : si le contrôleur ne répond pas sur le bus I²C, le démarrage le cherche une
  seconde fois, puis affiche « Écran tactile non détecté » ; les boutons restent utilisables jusqu'au redémarrage
  suivant. Le FT6336U répond sur l'appareil ; son absence n'a pas été provoquée.
- **Deux doigts côte à côte = un seul toucher** : le FT6336U confond deux doigts très proches et les rapporte comme
  un toucher unique (constat de CrossPink et CrossMux, projet sous licence MIT). Les gestes à deux doigts proposés
  dans les réglages du lecteur peuvent donc être manqués si les doigts sont trop proches. À vérifier sur l'appareil.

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
  - des correctifs du SDK FreeInk, appliqués à la compilation (`patches/freeink-sdk/`) ;
  - la compilation du C en `gnu17` (`scripts/c_std_gnu17.py`).
- Le port ESP32-S31 lui-même vient maintenant du SDK (dae6a49).

## Place en flash

L'application du 4 Plus, pilote EPDiy compris, occupe 92,0 % de sa partition (6 031 104 octets sur 6 553 600 à la
bêta 8) : 522 496 octets libres, dont 300 000 réservés aux mises à jour. La marge est plus faible que celle de l'EEGO
A4 ; c'est donc elle qui limite les ajouts communs.
