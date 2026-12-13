# Lot 1 — OrbitInk Diagnostics

Branche `develop/orbitink-next`. Cibles : EEGO A4 et Metalio E-Ink 4 Plus (code commun,
aucune partie propre à un appareil hors lecture VCOM).

## Ce que fait le lot

| Fonction | Où | État |
| --- | --- | --- |
| Journal sur carte SD, désactivé par défaut | Réglages > Système > Diagnostics > Journal sur carte SD | Fait |
| Verbosité : toutes les lignes compilées sont enregistrées (erreurs et information ; DBG seulement dans les builds de débogage) ; le réglage Niveau du journal a été retiré en 0.1.0-beta.2 | — | Fait (bêta.2) |
| Taille totale fixe de 4 Mo, répartie sur 3 fichiers tournants ; le réglage Taille du journal a été retiré en 0.1.0-beta.2 | `DiagnosticsLog::TOTAL_BYTES` | Fait (bêta.2) |
| Écritures groupées : tampon RAM (16 Ko en PSRAM, 4 Ko en RAM interne sans PSRAM), écriture à 4 Ko en attente, toutes les 30 s, avant veille, avant redémarrage réseau et avant le mode USB | `lib/Diagnostics/DiagnosticsLog` | Fait |
| Catégories : démarrage, système, affichage, VCOM, synchro, réseau, alimentation, lecture, performance | préfixe de 4 lettres sur chaque ligne | Fait |
| Anonymisation (activée par défaut) : URL, hôtes, identifiants, titres, auteurs, SSID/BSSID, IP, MAC, e-mails, empreintes, `crossink-<MAC>`, noms de fichiers ; modules Wi-Fi/OPDS/KOReader réduits à leur début de ligne | Anonymiser le journal | Fait |
| Historique des démarrages et mises en veille avec mesure batterie (`power.csv`) | automatique quand le journal est actif | Fait |
| Centre de diagnostic : journal, RAM interne, PSRAM, espace firmware, carte SD, état VCOM, batterie, synchro BookOrbit (livres en attente, positions en suspens, dernière requête), dernier démarrage (cause, réveil), dernier benchmark | Réglages > Système > Diagnostics > Centre de diagnostic | Fait |
| Benchmarks reproductibles : écriture/lecture SD 256 Ko vérifiée, CPU (FNV 4 Mo), copie PSRAM 2 Mo, rafraîchissement complet et rapide | Actions > Lancer les benchmarks (`bench.csv`) | Fait |
| Rapport complet anonymisé | Actions > Exporter le rapport (`report.txt`), ou portail web | Fait |
| Paquet unique anonymisé (rapport, journaux système et alimentation, benchmarks) : « Download all diagnostics » | portail web (`POST /api/diagnostics/bundle`) | Fait (bêta.2), durée sur l'A4 non mesurée |
| Suppression des fichiers de diagnostic | Actions > Supprimer les fichiers | Fait |
| Portail web : carte Diagnostics sur l'accueil, génération et téléchargement du rapport et du journal | `/api/diagnostics*` | Fait |

Tous les fichiers sont dans `/.crosspoint/diagnostics/` (détail : `docs/file-formats.md`,
API : `docs/webserver-endpoints.md`). Aucun identifiant BookOrbit/KOReader, dossier
`.crosspoint/` ou nom d'appareil n'est modifié. Ce n'est pas l'outil temporaire
`tools/metalio-probe`, qui reste sur sa branche.

### État VCOM affiché

- EEGO A4 : lecture seule de la NVS du SDK (`freeink_epd`). Avec le SDK épinglé
  (19a5bcc) : « calibré » ou « échec, valeur de repli 0x32 ». Avec le SDK de la PR #5
  (historique de 3 mesures) : « partiel n/3 » ou « calibré », plus le nombre de tentatives
  OrbitInk. Le lot ne lance aucune mesure.
- Metalio 4 Plus : valeur fixée au build (`ORBITINK_METALIO_VCOM_MV`) ou valeur générique
  du fabricant (1200 mV), signalée comme telle tant que la vraie valeur n'est pas lue.

## Mesures (environnement cloud, pas d'appareil)

| | Base `beta` 3414592 | Lot 1 | Écart |
| --- | --- | --- | --- |
| Image EEGO A4 | 6 017 808 o | 6 049 808 o | +32 000 o (budget 40 Ko) |
| Marge OTA EEGO A4 | 535 792 o | 503 792 o | |
| RAM statique EEGO A4 (data+bss) | 128 256 o | 128 800 o | +544 o |
| Image Metalio 4 Plus | 6 092 432 o | 6 125 760 o | +33 328 o |
| RAM statique Metalio | 133 212 o | 133 764 o | +552 o |

Mémoire dynamique : rien quand le journal est désactivé. Journal actif : 18,4 Ko en PSRAM
(tampon 16 Ko, bloc d'écriture 2 Ko, ligne 384 o), ou 6,4 Ko en RAM interne si la PSRAM
manque. Rapport : 4,4 Ko le temps de l'export. Le crochet de journalisation coûte un
pointeur atomique lu par ligne de log quand le journal est désactivé.

Performance : une ligne de log journalisée est copiée dans le tampon sous un mutex, sans
accès SD ; les écritures SD se font sur la boucle principale, au plus toutes les 30 s ou
par blocs de 4 Ko. Coût réel en autonomie : à mesurer sur l'appareil (voir plus bas).

Benchmarks du simulateur (valeurs de l'hôte, sans valeur pour l'appareil) : la ligne
est bien écrite et relue ; seules des mesures sur l'A4 serviront de référence.

## Tests

- Tests natifs `test/diagnostics` (8/8) : classement par catégorie, anonymisation (URL,
  clés, IP, MAC, e-mails, empreintes, identifiant d'appareil, noms de fichiers, modules
  sensibles), lignes tronquées, tampon circulaire (débordement compté, découpe aux fins de
  ligne). `LogRetentionTest` toujours vert.
- `test/scripts/test_i18n.py` vert (les 44 nouvelles chaînes sont en anglais et en
  français ; les autres langues reprennent l'anglais, que le firmware ne
  stocke pas). La carte du portail web reste en anglais : le portail n'a pas de traduction.
- Suite native complète : aucun nouvel échec. Les 10 échecs restants existent déjà sur
  `beta` (9 dus au GCC 13 du conteneur, et `I18nIntegrationTest` : le fichier biélorusse
  dépasse déjà la case de 64 Ko en mode benchmark).
- Simulateur (moteur de rendu réel) : réglages, centre de diagnostic, menu Actions,
  benchmark, export du rapport, journal écrit sur la carte simulée ; portail web :
  `/api/diagnostics`, génération du rapport, téléchargements, refus de `/download` sur le
  dossier caché. Captures dans les fichiers du projet `orbitink-next/lot1-captures/`.
- Builds : `eego_a4`, `metalio_eink4plus`, `simulator`, `metalio-4plus-simulator` OK.

## À valider sur l'appareil (EEGO A4)

1. Activer le journal, lire, mettre en veille, réveiller : `system.log` et `power.csv`
   se remplissent, aucun ralentissement perceptible au tournage de page.
2. Lancer les benchmarks deux fois : valeurs stables à quelques pour cent ; l'écran est
   propre après le rafraîchissement complet qui suit.
3. Exporter le rapport (appareil puis portail) et vérifier qu'il ne contient ni SSID, ni
   adresse du serveur, ni titre de livre.
4. Mode USB : brancher en disque USB avec le journal actif, éjecter ; le journal reprend
   au redémarrage sans fichier corrompu.
5. Laisser le journal actif une journée de lecture : comparer l'autonomie avec un jour
   sans journal (via `power.csv`).
6. VCOM : l'état affiché correspond à la NVS (après la PR #5 : progression n/3).

Metalio 4 Plus : mêmes points à l'arrivée de l'appareil, après les vérifications de
`docs/metalio-4plus/`.

## Limites connues

- Les lignes émises avant la lecture des réglages au démarrage ne sont pas journalisées
  (le journal démarre juste après `SETTINGS.loadFromFile()`).
- Pendant le mode disque USB, le journal reste en RAM jusqu'au redémarrage ; au-delà du
  tampon, les lignes sont comptées comme perdues.
- L'occupation de la carte SD n'est affichée que sur exFAT (compter FAT32 prend trop de
  temps).
- Le niveau débogage n'existe que dans les builds de débogage.
- L'anonymisation est une liste de motifs : un nouveau message contenant une donnée
  personnelle sous une forme non prévue passerait en clair. Les messages des modules
  d'identifiants sont coupés par prudence.
