#pragma once

// Every OrbitInk folder on the SD card, in one place (beta.3 n° 1, lot A of the /.orbitink/
// migration plan). Code names a data file as ORBITINK_DATA_DIR "/settings.json" and never
// spells the folder itself: scripts/check_storage_paths.py fails the build on a new literal.
//
// String-literal macros on purpose: they concatenate with literals at compile time
// (constexpr arrays, printf formats, initializer lists) at no cost.
//
// Today these are still the folders inherited from CrossPoint and CrossInk; the migration
// (lot C) changes them here only.

// Settings, state, credentials, statistics, book caches, plugins, diagnostics.
#define ORBITINK_DATA_DIR "/.crosspoint"
// The same folder's name without the leading slash, and the first letters of the 8.3 alias
// SdFat generates for it (".crosspoint" -> CROSSP~1), for checks on path components.
#define ORBITINK_DATA_DIR_NAME ".crosspoint"
#define ORBITINK_DATA_DIR_ALIAS_PREFIX "CRO"
// Sync journal, BookOrbit server note, hyphenation packs, language fonts.
#define ORBITINK_EXTRA_DIR "/.crossink"
// Reading statistics backups made from Settings.
#define ORBITINK_STATS_BACKUP_DIR "/.crossink-stats-backup"

// The /.orbitink/ migration (lib/StorageMigration) names both layouts explicitly: the
// folders an older firmware uses, and the single folder OrbitInk moves them into. Only the
// migration may use these; everything else goes through the macros above.
#define ORBITINK_LEGACY_DATA_DIR "/.crosspoint"
#define ORBITINK_LEGACY_EXTRA_DIR "/.crossink"
#define ORBITINK_LEGACY_STATS_BACKUP_DIR "/.crossink-stats-backup"
#define ORBITINK_MIGRATED_DATA_DIR "/.orbitink"
// Inside ORBITINK_MIGRATED_DATA_DIR: the migration journal, the statistics backups and the
// archives of an older firmware's independent data folder.
#define ORBITINK_MIGRATION_JOURNAL "migration.txt"
#define ORBITINK_MIGRATED_STATS_BACKUP_NAME "stats-backup"
#define ORBITINK_LEGACY_ARCHIVE_DIR "legacy"
// Beside it at the root: an incomplete /.orbitink found without a journal is set aside here.
#define ORBITINK_PARTIAL_DIR_PREFIX "/.orbitink-partial-"
