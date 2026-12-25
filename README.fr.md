[English](README.md) · Français

<p align="center">
  <img src="assets/branding/orbitink-banner.svg" alt="OrbitInk — Your reading. In sync." width="100%">
</p>

J’ai créé **OrbitInk** pour mon **EEGO Reader A4** afin de pouvoir poser ma liseuse, ouvrir le même livre dans [BookOrbit](https://github.com/bookorbit/bookorbit) sur le Web et reprendre ma lecture au bon endroit. Avec ton propre serveur BookOrbit, tu peux synchroniser ta progression, tes surlignages et tes signets dans les deux sens.

OrbitInk est mon projet personnel de firmware pour liseuse E-Ink. Je le partage avec la communauté sans engagement de support.

<p align="center">
  <img src="docs/images/screenshots/home.png" alt="Accueil d’OrbitInk, avec la lecture en cours, sa progression et la dernière synchronisation" width="276">
</p>

**[Wiki](https://github.com/Springwip/OrbitInk/wiki/Accueil) · [Télécharger pour l’EEGO Reader A4](https://github.com/Springwip/OrbitInk/releases) · [Guide d’installation](docs/installation.md) · [Guide d’utilisation](https://github.com/Springwip/OrbitInk/wiki/User-guide)**

> **Avant l’installation**, sauvegarde ta carte SD et choisis le fichier A4 correspondant exactement à ton appareil. Vérifie si la version est marquée comme préversion. Les versions de test peuvent contenir des bugs. Sur un réseau non fiable, utilise une version qui vérifie les certificats des serveurs.

## De la bibliothèque à la lecture

<table>
  <tr>
    <td width="33%" valign="top"><img src="docs/images/screenshots/library.png" alt="Bibliothèque" width="100%"><br><strong>Bibliothèque</strong><br>Parcours les couvertures ou regroupe tes livres par série.</td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/book.png" alt="Fiche du livre" width="100%"><br><strong>Fiche du livre</strong><br>Lis le résumé et retrouve ton chapitre.</td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/reader.png" alt="Lecture" width="100%"><br><strong>Lecture</strong><br>Ajuste la police et les marges à ton confort.</td>
  </tr>
  <tr>
    <td width="33%" valign="top"><img src="docs/images/screenshots/reader_menu.png" alt="Menu de lecture" width="100%"><br><strong>Menu de lecture</strong><br>Retrouve un signet ou une annotation sans quitter le livre.</td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/catalog.png" alt="BookOrbit" width="100%"><br><strong>BookOrbit</strong><br>Vérifie ta progression et lance la synchronisation avec ton serveur.</td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/stats.png" alt="Statistiques" width="100%"><br><strong>Statistiques</strong><br>Suis ton temps de lecture et ton activité jour après jour.</td>
  </tr>
</table>

*Captures du simulateur EEGO Reader A4 avec des livres fictifs. L’interface peut varier selon la version.*

## Lire hors ligne et synchroniser à la connexion

Tu peux lire les livres de ta carte SD sans serveur. Pour synchroniser ta lecture, utilise **le même fichier EPUB** des deux côtés. Connecte OrbitInk avec les identifiants de synchronisation KOReader générés par ton serveur BookOrbit. Ton mot de passe habituel pour le site ne fonctionne pas ici.

[Configurer BookOrbit](https://github.com/Springwip/OrbitInk/wiki/Bookorbit-integration#setting-up-your-bookorbit-account) · [Synchroniser les surlignages et les signets](https://github.com/Springwip/OrbitInk/wiki/Bookorbit-integration#syncing-highlights-and-bookmarks)

## Autres appareils

La **Metalio E-Ink 4 Plus** reste expérimentale. Je n’ai pas encore validé le firmware sur ce matériel. Je déconseille de l’installer sur cet appareil.

<table>
  <tr>
    <td width="33%" valign="top"><img src="docs/images/screenshots/metalio_home.png" alt="Accueil sur le simulateur de la Metalio E-Ink 4 Plus" width="100%"></td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/metalio_library.png" alt="Bibliothèque sur le simulateur de la Metalio E-Ink 4 Plus" width="100%"></td>
    <td width="33%" valign="top"><img src="docs/images/screenshots/metalio_book.png" alt="Fiche du livre sur le simulateur de la Metalio E-Ink 4 Plus" width="100%"></td>
  </tr>
</table>

*Captures du simulateur Metalio E-Ink 4 Plus avec des livres fictifs.*

## Pour aller plus loin

[Notes de version](CHANGELOG.md) · [Dépannage](https://github.com/Springwip/OrbitInk/wiki/Troubleshooting) · [Compiler depuis `develop`](docs/development/getting-started.md)

Les guides liés à cette page sont en anglais.

## Crédits

OrbitInk s’appuie sur [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), [CrossInk](https://github.com/uxjulia/CrossInk), [CrossInk BookOrbit](https://github.com/agosez/CrossInk-Bookorbit) et [BookOrbit](https://github.com/bookorbit/bookorbit).

[Licence MIT](LICENSE) · [Crédits et licences tierces](NOTICE.md)
