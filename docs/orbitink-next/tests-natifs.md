# Tests natifs (CTest) : échecs préexistants et leurs causes

Suite native `test/` (CMake/CTest, hôte Linux, GCC 13). État au commit
`a1e6e26` : **2 629 tests sur 2 629 réussis**, aucun test désactivé, supprimé
ou assoupli.

Avant ce commit, 25 entrées échouaient ou ne compilaient pas (`_NOT_BUILT`).
La CI ne lance pas cette suite, d'où leur accumulation. Chaque échec a une
cause identifiée, corrigée à la source :

| Tests concernés | Cause | Correction |
| --- | --- | --- |
| ReaderRestartStatsRegression, ReaderStatsLatencyRegression, DailyReadingStatsTest, StatsStorageTest, ReadingSessionJournalTest, ReadingSessionCheckpointTest, PreparedProgressTest, ProgressSyncTest, ProgressSyncSpRsaTest | `ReadingStatsUtils.cpp` utilisait `snprintf` sans inclure `<cstdio>` (l'en-tête n'arrivait qu'indirectement dans le simulateur) | inclusions propres `<HalClock.h>`, `<cstdio>`, `<ctime>` |
| ClippingSyncTest, ClippingDownloadTransportTest, ClippingUploadCompatibilityTest, BookmarkStoreLowMemoryRegression | bouchons `HalStorage.h` sans `<cstdint>`/`<cstddef>` (`uint8_t`, `SIZE_MAX`) ; `O_RDONLY` absent du bouchon alors que `SyncLog.cpp` l'utilise | inclusions et constante ajoutées aux bouchons |
| AssetDownloadTest | **risque réel** : le chemin de sauvegarde `<chemin>.old` pouvait être tronqué sans erreur si le chemin approchait `MAX_PATH` ; le bouchon de journal tronquait volontairement comme le vrai journal mais GCC 13 le signalait | `AssetDownloadService` vérifie la longueur et échoue proprement avec un message ; le bouchon utilise la valeur de retour de `snprintf` |
| AssetCompanionStoreTest | faux positif `-Wrestrict` de GCC 13 (deux membres distincts de la même structure, vus à travers un cast `uint8_t*`) | avertissement neutralisé pour ce seul appel, avec commentaire |
| EegoUidRegression | **risque réel** : `%lu` d'un `uint32_t` dans un tampon de 9 octets ; l'UID usine tient sur 24 bits (8 chiffres) mais rien ne le garantissait | valeur hors plage refusée et résultat de `snprintf` vérifié, avec journal |
| EegoFrontlightVariantRegression | le bouchon `Arduino.h` du test n'incluait pas `<math.h>` alors que le vrai `Arduino.h` le fait (`powf`/`logf` du SDK) | bouchon aligné sur le vrai en-tête |
| EegoPanelIdleRegression | fixture C++ générée sans `<cstdint>` | inclusion ajoutée |
| CrashTaskContextRegression, PluginDownloadLifecycleRegression | boucles `for (const auto x : {...})` copiant des paires, refusées par `-Werror=range-loop-construct` | `const auto&` |
| TouchActionButtonsTest | `BaseTheme.h` inclut désormais `AppCapabilities.h` : chemin `include/` et macros de capacité absents du test | chemin et macros (`SIMULATOR`, tactile) ajoutés |
| TransferReliabilityRegression | `WebJsonWriter` a quitté `CrossPointWebServer.cpp` pour son propre en-tête ; le test cherchait le texte à l'ancien endroit | le test lit `WebJsonWriter.h` |
| PatchAnimatedGif | le script de correctif d'AnimatedGIF corrige aussi `AnimatedGIF.cpp` (minuterie de trame) ; la fixture ne créait pas ce fichier | fixture complétée, avec vérification du résultat et de l'idempotence |
| ImageProbeFramebufferRegression | régression R3 : le dictionnaire R3 renvoie `DictionaryHistoryRequest` et ouvre l'historique via `onReaderMenuConfirm` | types ajoutés à la fixture |
| StorageAndBrowsingRegression | régression R3 : la Bibliothèque R3 calcule la taille de page de la grille (`gridPageSize()`, 4 sur l'A4, 6 sur la Metalio) | méthode ajoutée à la fixture, plus un cas de page de 4 livres |

Commandes :

```sh
cmake -S test -B build-tests
cmake --build build-tests -j4 -- -k
cd build-tests && ctest -j4
```
