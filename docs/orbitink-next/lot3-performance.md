# Lot 3 — Performance & Power

Branche `develop/orbitink-next`. Statuts : Planifié, En développement, Implémenté, Tests
automatiques, Simulateur, Appareil, Dans main, Publié.

Règle du lot (feuille de route) : mesurer d'abord, puis n'optimiser que ce que la mesure
justifie, avec une mesure avant/après sur l'appareil. Rien n'a encore tourné sur un
appareil : ce lot commence donc par l'instrument de mesure.

## 3a — Consommation de la batterie, éveil et veille

Statut : Implémenté · Tests automatiques · Simulateur (affichage seulement : le
simulateur n'a pas de batterie). Appareil : à valider.

Le Centre de diagnostic (et le rapport, et la carte du portail web) affichent
**Consommation de la batterie** : « éveillée 4,0 %/h, en veille 2,0 %/jour ».

Source : le journal d'alimentation du lot 1 (`/.crosspoint/diagnostics/power.csv`, puis
`power.1.csv`), qui note le niveau à chaque démarrage et à chaque mise en veille quand le
journal SD est actif. Chaque paire démarrage → veille donne une période d'éveil (durée
tirée de `uptime_ms`), chaque paire veille → démarrage une période de veille (durée tirée
de l'horodatage à la minute). Sont ignorées : les périodes en charge ou à l'état de
charge inconnu, celles dont le niveau est inconnu, les veilles sans horloge réglée. Un
taux n'est affiché qu'après une heure d'éveil ou un jour de veille cumulés ; avant,
« Pas encore assez de données ».

Code : `lib/Diagnostics/PowerSummary.{h,cpp}` (logique pure, 3 tests natifs dans
`test/diagnostics`), lecture en flux par blocs de 512 octets dans
`Diagnostics::capture()` (768 octets alloués le temps de la lecture, rien de gardé).
Rapport : ligne `awake_seconds=… awake_tenths_per_hour=… sleep_minutes=…
sleep_tenths_per_day=… wakes=…` dans `[battery]`. API : `battery.awakeTenthsPerHour`,
`battery.sleepTenthsPerDay` dans `/api/diagnostics`.

Limites : le niveau est en points entiers (estimation de la jauge) ; il faut plusieurs
jours de journal pour un taux fiable. Le journal SD est éteint par défaut : l'activer
pour mesurer.

À valider sur l'appareil : activer le journal, lire normalement une semaine, comparer
avec l'impression d'autonomie ; vérifier la durée d'ouverture du Centre avec un
`power.csv` plein (96 Ko).

## 3b — Optimisations et préréglage autonomie

Statut : Planifié. Procédure de mesure : flasher la build `eego_a4-debug`, qui active
le journal SD par défaut et les traces `PERF` (entrée d'activité → première image, rendu
de chaque page), lire une semaine, puis récupérer le rapport. Attend ces mesures de référence sur l'EEGO A4 (3a, benchmarks du lot 1,
traces `PERF`) : sans elles, aucun changement de fréquence CPU, de Wi-Fi ou de
rafraîchissement ne peut être justifié ni comparé.

Pistes, dans l'ordre où la mesure les départagera :

| Piste | Existant | Mesure attendue |
| --- | --- | --- |
| Fréquence CPU par état (lecture, réseau, veille) | `HalPowerManager::setPowerSaving()`, 80 MHz après inactivité sur S3 | %/h éveillée, temps de rendu de page |
| Coupure Wi-Fi au plus tôt, synchro à la mise en veille | `WifiPowerSaveGuard`, `boSyncOnSleep` | %/jour en veille, durée des réveils de synchro |
| Accès SD au réveil | magasins chargés à la demande | temps démarrage → première page (`PERF first frame`) |
| Préréglage « autonomie maximale » | réglages existants seulement (veille, inclinaison, synchro à la veille) | avant/après sur une semaine |

