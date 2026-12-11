# metalio-probe

Outil **temporaire** de diagnostic matériel de la Metalio E-Ink 4 Plus, en **lecture seule**, pour macOS.

Il sert une seule fois : à la réception de la liseuse, avant toute installation d'OrbitInk ou modification du
firmware constructeur. Il réalise deux sauvegardes intégrales de la flash, lit l'identité et la sécurité de
l'ESP32-S31, analyse hors ligne le contenu, puis produit des rapports.

> **Statut : jamais exécuté sur un appareil physique.** Tout a été validé contre un appareil simulé qui parle le
> protocole du ROM d'Espressif (voir « Tests »). La première exécution réelle sera aussi la première validation.
> Une commande refusée par la garde arrête l'étape en cours sans rien écrire : c'est le comportement attendu en
> cas de surprise.

Cette branche `tools/metalio-probe` est orpheline : elle ne partage aucun historique avec `main` ou `beta` et ne
doit jamais y être fusionnée. Elle sera supprimée après accord, une fois les connaissances utiles reportées dans
la documentation permanente d'OrbitInk (voir [docs/fin-de-vie.md](docs/fin-de-vie.md)).

## Démarrage rapide

```sh
git clone --branch tools/metalio-probe --single-branch https://github.com/Springwip/OrbitInk.git metalio-probe
cd metalio-probe
./metalio-probe --simulation   # répétition générale sans liseuse (données inventées)
./metalio-probe                # le jour J, liseuse branchée
```

Le lanceur trouve un Python 3.10+ (Homebrew ou python.org ; le Python 3.9 d'Apple ne convient pas à esptool 5),
crée l'environnement isolé `.venv/` et y installe les versions figées de `requirements.txt` (esptool 5.7.0).
C'est le seul moment où le réseau est utilisé ; l'outil lui-même refuse toute connexion réseau.

Options utiles : `--port /dev/cu.usbmodemXXXX`, `--sortie DOSSIER`, `--sans-journal`, `--duree-journal 40`,
`--analyser SAUVEGARDE.bin` (réanalyse hors ligne), `./metalio-probe tests` (suite de tests).

## Déroulé de l'assistant

1. **Contrôle préalable** : Python, esptool ≥ 5.7.0 avec la cible `esp32s31`, espefuse S31, espace disque, dossier
   de sortie hors de tout dépôt Git (par défaut `~/Documents/metalio-probe/`).
2. **Observations manuelles** (facultatives) : version du firmware affichée, révision de carte, étiquette de la
   dalle, « Black depth », version Bluetooth et batterie du menu de test. Elles sont marquées « observation
   manuelle » dans les rapports.
3. **Port USB** : détection automatique des ports Espressif (`/dev/cu.*`, VID 0x303A).
4. **Mode téléchargement** : tentative automatique (la puce redémarre dans son ROM, le firmware n'est pas lancé),
   puis assistance pas à pas pour la combinaison BOOT + mise sous tension si besoin.
5. **Compatibilité** : refus de toute puce autre que l'ESP32-S31.
6. **Identité et sécurité** : description et révision de la puce, PSRAM intégrée (eFuse), quartz, MAC,
   informations de sécurité du ROM, puis tous les eFuses via espefuse.
7. **Flash** : stub officiel chargé en RAM, identifiant JEDEC, taille, registres d'état, table SFDP.
8. **Double extraction** : deux lectures intégrales dans la même session (aucun redémarrage du firmware entre
   elles), SHA-256 de chacune, comparaison, plus le MD5 calculé par la puce elle-même.
9. **Analyse hors ligne** : bootloader (attendu à 0x2000 sur l'S31), table des partitions et écart avec celle du
   fabricant, applications (version, ESP-IDF, intégrité), partition OTA active, NVS, coredump, indices dans le
   firmware.
10. **Facultatif, après les sauvegardes** : redémarrage sur le firmware constructeur, capture du journal de
    démarrage et une requête de lecture `@VCOM panel.get` (VCOM calibré et identifiant de dalle, stockés dans la
    puce Bluetooth). Le firmware s'exécute alors normalement et peut mettre à jour ses propres données.
11. **Rapports** et procédure de restauration.

## Ce qui est produit

```
metalio-4plus-AAAAMMJJ-HHMMSS/
  brut/          NE PAS PARTAGER : flash-complete-1.bin, flash-complete-2.bin, SHA256SUMS, efuses.json,
                 nvs-complet.json, puce.json, table-partitions.bin, journal-demarrage.log, vcom.json
  rapports/      rapport.md, rapport.json (complets : contiennent MAC et identifiants), partitions.csv
  partage/       rapport-expurge.md, rapport-expurge.json (à transmettre pour analyse)
  restauration/  PROCEDURE-RESTAURATION.md (manuelle, jamais exécutée par l'outil)
```

Chaque information porte sa provenance : **extrait** (lu sur l'appareil), **déduit** (interprété à partir des
données extraites), **documentation** (uniquement les sources du fabricant), **observation manuelle**. Le rapport
liste aussi ce qui n'est pas accessible et pourquoi, et des recommandations techniques pour OrbitInk.

Le rapport expurgé masque les adresses MAC, identifiants uniques, numéro de série, contenu des blocs de clés
eFuse, valeurs NVS textuelles et binaires, mots de passe et noms de réseau, adresses IP.

## Lecture seule : comment c'est garanti

- **Garde au point de passage unique** (`metalio_probe/safety.py`) : chaque trame envoyée par esptool est décodée
  avant envoi. Seules les commandes de lecture sont admises ; écriture et effacement de flash, exécution de
  code, gravure d'eFuse et toute commande inconnue sont refusées avant qu'un octet ne parte. Les écritures de
  registres sont limitées à trois blocs volatils de l'S31, et le contrôleur SPI ne peut déclencher que des
  commandes flash de lecture (RDID, RDSR, SFDP, UID). Le bloc eFuse est interdit en écriture sans exception.
- **Pas de fonction d'écriture dans le code** : l'objet `ReadOnlyDevice` n'expose que des lectures ; un test
  analyse le code source et échoue si une fonction d'écriture, de gravure ou de lancement de processus y apparaît.
- **Console du firmware** : la seule trame possible est `@VCOM {"id":N,"cmd":"panel.get"}` ; toute autre
  écriture sur le port est refusée.
- **Réseau coupé** dans le processus ; ports réseau d'esptool (`rfc2217://`, `socket://`) refusés.
- **Restauration** : seulement un document ; aucune commande n'est lancée.
- **Sauvegardes** passées en lecture seule sur le disque ; un fichier interrompu est renommé `*.incomplet`.

Protections matérielles : si le mode téléchargement sécurisé, Secure Boot ou le chiffrement de la flash sont
actifs, l'opération concernée s'arrête et le rapport explique la limitation. L'outil ne tente aucun contournement.

## Tests

`./metalio-probe tests` lance 124 tests. Le cœur est un faux port série (`metalio_probe/simulation.py`) qui émule
le ROM puis le stub d'une ESP32-S31 : le **vrai** esptool 5.7.0 y détecte la puce, charge le stub, lit la flash et
les eFuses, à travers la même garde que sur l'appareil. Les données y sont inventées.

Couverture : détection du matériel et des ports, puce inattendue, appareil muet, port absent, coupure pendant
une extraction, interruption par l'utilisateur, extractions différentes, mode téléchargement sécurisé, Secure
Boot et chiffrement, chaque chemin d'écriture d'esptool et d'espefuse (bloqué, zéro écriture reçue par le faux
appareil), concordance des constantes de la garde avec esptool, lecture eFuse sans aucune écriture de registre,
table des partitions, images validées aussi par le parseur d'esptool, NVS comparée au générateur officiel
d'Espressif, journaux, rapports, expurgation, empreintes compatibles `shasum -a 256 -c`.

Ce que les tests ne prouvent pas : le comportement réel du ROM de l'S31, de son USB Serial/JTAG sous macOS, de la
combinaison de touches du mode téléchargement et du firmware constructeur v2.0.90.

## Sources

Voir [docs/sources-et-verifications.md](docs/sources-et-verifications.md).
