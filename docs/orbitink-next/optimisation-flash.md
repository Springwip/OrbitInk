# Optimisation de la mémoire flash (EEGO A4 et Metalio 4 Plus)

Plan de Joel du 12/12/2026 (09:37Z) : libérer de la place dans la partition OTA avant de
terminer R3, étape par étape, chaque étape mesurée et livrée dans un commit séparé.
Plancher : au moins 300 000 o de réserve dans l'emplacement OTA de 6 553 600 o.

Toutes les tailles viennent de vraies compilations (`pio run -e eego_a4`, fichier
`firmware.bin` ; `pio run -e metalio_eink4plus`, ligne « Flash: » de PlatformIO). Les temps
viennent du simulateur : ils devront être confirmés sur l'appareil.

## Récapitulatif

| Étape | A4 firmware.bin | Gain net | Réserve OTA A4 | RAM statique A4 | Metalio (app) |
| --- | --- | --- | --- | --- | --- |
| Avant (R3 Diagnostics, b2c6686) | 6 253 552 o | – | 300 048 o | 129 440 o | – |
| XTC désactivé sur les appareils (`ORBITINK_APP_CAP_XTC=0`) | 6 194 976 o | −58 576 o | 358 624 o | – | – |
| Écran R3 Mises à jour (a157348, pour mémoire) | 6 199 472 o | +4 496 o | 354 128 o | 129 480 o | 6 279 768 o |
| 1. Bitter sur la carte SD | 5 779 760 o | −419 712 o | 773 840 o | 129 488 o (+8) | 5 860 154 o (−419 614) |

## Étape 1 : Bitter sur la carte SD

### Ce qui change

- Les quatre fichiers Bitter (régulier, gras, italique, gras italique : 421 280 o de
  contours TrueType) ne sont plus intégrés au firmware. Lexend Deca reste intégrée.
- Le firmware les lit dans un pack de ressources sur la carte : `/fonts/Bitter/`
  (ou `/.fonts/Bitter/`), fichiers `Bitter-Regular.ttf`, `Bitter-Bold.ttf`,
  `Bitter-Italic.ttf`, `Bitter-BoldItalic.ttf`, avec `OFL.txt` (licence SIL OFL 1.1) et
  `README.txt`.
- `scripts/build_bitter_pack.py <dossier> [--zip]` fabrique le pack à partir des sources
  du dépôt (`lib/EpdFont/scalableFonts/bitter_*.ttf`) et vérifie la somme de contrôle de
  chaque police. Le zip fait 215 804 o.
- Aucun téléchargement, aucun accès réseau : le pack se copie comme n'importe quel fichier
  (USB, portail web, WebDAV).

### Comportement

- **Choix conservé.** Le réglage « Bitter » de l'utilisateur n'est jamais modifié.
- **Pack absent, incomplet, illisible ou corrompu** (fichier manquant, tronqué, somme de
  contrôle fausse, glyphe « T » impossible à dessiner) : les livres s'affichent en Lexend
  Deca, sans erreur ni redémarrage. La liste des polices affiche « Bitter (SD pack
  missing) » / « Bitter (pack SD absent) ». Quand le pack revient, Bitter revient.
- **Sans carte SD** : même repli sur Lexend Deca ; pas de plantage.
- **Famille SD nommée Bitter** : la liste des polices personnalisées ne la montre plus ; un
  ancien choix de cette famille devient le choix intégré « Bitter » (une seule sauvegarde
  des réglages).
- **Fichiers ouverts** : chaque police est chargée en PSRAM puis le fichier est fermé.
  Rien ne reste ouvert sur la carte (mode USB, envois web).

### Mesures

| Mesure | Avant | Après | Écart |
| --- | --- | --- | --- |
| firmware.bin A4 | 6 199 472 o | 5 779 760 o | −419 712 o (brut : 421 280 o de polices) |
| Réserve OTA A4 | 354 128 o | 773 840 o | +419 712 o |
| RAM statique A4 | 129 480 o | 129 488 o | +8 o |
| Metalio 4 Plus (app) | 6 279 768 o | 5 860 154 o | −419 614 o |
| RAM statique Metalio | 134 452 o | 134 460 o | +8 o |
| PSRAM, Bitter choisi | 0 (lu dans la flash) | 421 280 o résidents | +421 280 o |
| PSRAM, autre police | 0 | 0 | 0 |
| Chargement du pack (simulateur) | – | 6 ms | à mesurer sur l'appareil |

- **PSRAM.** Les polices intégrées étaient lues directement dans la flash. Les polices du
  pack sont copiées en PSRAM (8 Mo sur l'A4) seulement quand Bitter est choisi, et
  libérées quand le pack change. Le cache de glyphes (2 Mo) ne change pas.
- **Temps de rendu.** Les glyphes sont rastérisés depuis la PSRAM au lieu de la flash
  projetée en mémoire : le coût attendu est équivalent. À mesurer sur l'appareil
  (ouverture d'un livre en Bitter, première page, tourne-page).
- **Batterie.** Une lecture unique de 421 Ko sur la carte au premier usage de Bitter
  après le démarrage ou un changement de pack. Ensuite, aucun accès à la carte.
- **Caches de mise en page.** L'identité des polices Bitter dépend maintenant du contenu
  du pack. Les livres en Bitter refont donc leur mise en page une fois. Les identités de
  Lexend Deca ne changent pas : leurs caches restent valides.
- **Retour à la version précédente.** L'ancienne version contient Bitter et lit le même
  réglage : elle affiche Bitter normalement (avec une nouvelle mise en page). Le pack
  reste sur la carte sans gêner.

### Tests

- Test de fumée du simulateur (`scripts/run_simulator_smoke_test.py`, qui installe le
  pack dans la carte simulée) : réussi. Le nouveau contrôle `verifyBitterSdPack` vérifie :
  - le chargement, l'identité 12 pt distincte de Lexend, la détection du pack ;
  - que le registre des polices SD ne montre pas Bitter ;
  - le repli sur Lexend Deca sans pack, avec un pack incomplet, un fichier tronqué et un
    fichier corrompu, sans changer le réglage enregistré ;
  - le retour du pack avec la même identité ;
  - la conversion d'une famille SD « Bitter » en choix intégré, avec une seule sauvegarde.
- Compilations A4 et Metalio réussies.

### À valider sur l'appareil

1. Copier le pack dans `/fonts/Bitter/`, choisir Bitter, ouvrir un livre : la police doit
   être Bitter ; le journal série montre `Bitter loaded from the SD pack in … ms`.
2. Retirer le pack (ou la carte) : Lexend Deca s'affiche, le réglage reste « Bitter (pack
   SD absent) », aucun redémarrage.
3. Remettre le pack : Bitter revient.
4. Mesurer le temps d'ouverture d'un livre et de la première page en Bitter, avant et après.
