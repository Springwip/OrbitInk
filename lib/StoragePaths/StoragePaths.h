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
