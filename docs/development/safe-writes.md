# Safe writes on the SD card

beta.3 n° 19 (SDF-2). How the firmware's files survive a power cut, and what makes that true
on the card's file system (SdFat, FAT32 and exFAT).

## The defects

SdFat 2.3.1 as published had three orders that a power cut could turn into two files sharing
the same data (one silently overwriting the other later):

| Operation | Published order | A cut in between leaves |
| --- | --- | --- |
| `remove()` | frees the clusters, then marks the entry deleted | an entry pointing at free clusters |
| `open(O_TRUNC)`, `truncate()` to 0 | frees the chain, then writes the emptied entry | the same |
| `rename()` | writes the new entry, then deletes the old one | two entries on one chain |

The next file written takes the free clusters, so the stale entry and that file share them.
With two entries on one chain, removing either one (as a store's recovery does with a
leftover `.tmp` or `.bak`) frees the chain the other still uses.

On exFAT, `rename()` also created the new entry set empty before filling it (a cut left an
empty file under the new name), and a broken set (cut while written) hid the set right after
it from lookups by name.

## What the firmware does now

- `HalStorage::remove()`, `rmdir()` and `removeDir()` go through
  `lib/StorageMigration/SdFatSafeRemove.h`: the entry is erased first, then the clusters
  freed (`removeEntryFirst`, SdFat patches 0004-0008). When another entry of the same folder
  starts at the same cluster (a cut rename), only the entry is erased (`removeEntryOnly`).
  `remove()` scans the file's folder for that; `removeDir()` scans each folder once.
- A file with the FAT read-only attribute is refused by `remove()` and stops `removeDir()`,
  as SdFat `remove()` did before (RO-1). Folders are not checked, like SdFat `rmdir()`.
- SdFat patch 0010 (FAT) and 0007 (exFAT): `open(O_TRUNC)` and `truncate()` to 0 write the
  emptied entry before freeing the chain.
- SdFat patch 0009 (exFAT): `rename()` creates the new set already filled; every file entry
  starts a new set in lookups and listings. A new set across two sectors is written with its
  file and stream entries not in use, then put in use once the name entries are on the card,
  so a cut never leaves a nameless set holding a live file's clusters (XLINK-ex). The
  migration cut test checks this with `test/scripts/exfat_accounting.py` (no cluster used by
  two entries, none used but free).
- SdFat patch 0005: the `~HHHH` short alias varies with each try (ALIAS-1), so a batch of long
  names sharing a prefix (a series moved into one folder) cannot run out of tries.

- SdFat patch 0011 (exFAT): the search for free space ends on a full card. It never did when it
  began at the first cluster, which is where it begins once the last cluster has been taken, so
  the write never returned.

A cut can now only leak clusters (lost free space), which a card check on a computer gives
back. Restart the reader before checking the card: its recovery finishes interrupted saves.

How much a cut leaks (FSCK-1-b): at most the chain of the one file being removed or emptied
when the power went, because its entry is already gone and its clusters not yet marked free.
Most cuts leak nothing or one cluster; the largest measured leaks are the 5,000-byte stale
temporary file of the safe-write test (10 clusters of 512 bytes) and the 3,000-byte foreign
journal of the migration test (6 clusters). On a card with 32 KB clusters, a small settings
or progress file is one cluster.

`HalStorage::removeDir()` (`sdfat_safe::removeTree`) sweeps each folder once for shared chains
and removes files through the handle the listing opened, with no lookup by name: removing a
folder of n files reads the folder a few times instead of n times (1,000 files on the test
image: 7,517 sector reads, against 116,079 with SdFat `remove()` per path before SDF-2 and
318,846 with a safe removal per path).

## Inventory of the write paths

Every removal in `src/` and `lib/` goes through `Storage.remove`, `Storage.rmdir` or
`Storage.removeDir` (no direct SdFat `remove()` outside `HalStorage`), and every rewrite opens
with `O_TRUNC` (`SDCardManager::openFileForWrite` or `Storage.open(..., O_TRUNC)`), so the
fixes above cover them without per-caller changes:

- temporary file, then `atomic_file::publish` (rename to `.bak`, rename, remove `.bak`):
  `PersistableStore` stores (settings, state, recent books, Wi-Fi, BookOrbit stores...),
  `BookmarkStore`, `SettingsBackup`, `SleepImageDeck`;
- the same pattern written by hand: `ClippingStore`, `StatsStorage`, `BookOrbitDownloadIndex`,
  `BookOrbitHomeStore`, `BookOrbitHomePagesStore`, `BookOrbitDeviceScan`, `LookupHistory`,
  `Dictionary` (`.qidx`), `BookCacheUtils`;
- staged file (`.part` or a staging path), then published (`FilePublication`, file swaps):
  asset packs (`AssetCompanionStore`), downloads (`HttpDownloader`), web and WebDAV uploads,
  screenshots;
- rewritten in place with `O_TRUNC` (no temporary file, so a cut can leave the file empty or
  partial, by design for these small notes): `BookOrbitServerInfo`, `BookOrbitSyncMarkerFile`;
  `ReadingDailyMinutes` is created with `O_TRUNC` and then updated slot by slot;
- appended (`O_APPEND` / `O_AT_END`): logs (`DiagnosticsLog`, `TraceLog`, `SyncLog`),
  `SyncIds`, clippings: a cut loses at most the last line.

## Limits

- A rename across two folders cut between its two writes is not detected by
  `SdFatSafeRemove.h` (it scans the file's own folder). The firmware renames across folders
  only to move books and book caches (`BookMoveUtils`), never in its saves; the data-folder
  migration handles its own case (`lib/StorageMigration`).
- Truncating to a non-zero length keeps SdFat's order (end-of-chain mark, then the rest
  freed): a cut leaks the rest and leaves the entry's size larger than its chain until the
  next write. No firmware path does it.
- exFAT set checksums are written last: a cut rename can leave a set with a wrong checksum.
  SdFat reads it; the recovery removes it as a shared entry. `fsck.exfat` reports it.

## Tests

- `test/scripts/test_safe_write_sdfat.py`: the store save (same `atomic_file` code, `O_TRUNC`
  temporary, removals through `SdFatSafeRemove.h`) on the real patched SdFat over FAT32 and
  exFAT images, cut after every sector write; the next boot recovers, writes a large file that
  takes the free clusters and saves again: no file may change under another, `fsck` may only
  report leaked clusters. Mutants (plain `remove()`, FAT32 without patch 0010) must fail. It
  also bounds the sector reads of `removeDir()` (50, 300 and 1,000 files) and runs it on the
  two entries of a cut rename (a mutant without the shared-chain sweep must fail).
  Mode `readonly`: a read-only file survives `remove()` and `removeDir()` on FAT32 and exFAT,
  and goes once the attribute is cleared.
  Mode `fullcard`: writing until the card is full ends with a refused write on FAT32 and exFAT;
  the mutant without patch 0011 must hang.
- `test/scripts/test_storage_migration_sdfat.py`: the same sweep for the data-folder move.
- `test/scripts/test_sdfat_lookup_corpus.py`: folder reading identical before and after the
  patches on a varied corpus (with a 20-volume series), and ALIAS-1 with `millis()` frozen.
- `test/scripts/test_sdfat_patches.py`: patch hashes, cache behaviour, idempotence.
