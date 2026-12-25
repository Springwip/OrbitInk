#!/usr/bin/env bash
# Regenerate every icon header listed by src/components/icons/*.manifest, then format them.
# Each line below is the command its manifest documents. Extra arguments (for example
# --legacy-raster) are passed to every call.
set -euo pipefail
cd "$(dirname "$0")/.."

ICONS=src/components/icons
gen() { python3 scripts/generate_icons.py "$@" "${EXTRA_ARGS[@]}"; }
EXTRA_ARGS=("$@")

gen --library tabler --manifest $ICONS/bookOrbitHomeIcons.manifest --sizes 24 --out $ICONS/bookOrbitHomeIcons.h
gen --library tabler --manifest $ICONS/bookOrbitHomeIcons32.manifest --sizes 32 --out $ICONS/bookOrbitHomeIcons32.h
gen --library lucide --manifest $ICONS/bookOrbitIcons.manifest --sizes 32 --out $ICONS/bookOrbitIcons.h
gen --library lucide --manifest $ICONS/frontlightHeaderIcons.manifest --sizes 28 --out $ICONS/frontlightHeaderIcons.h
gen --library lucide --manifest $ICONS/keyboardIcons.manifest --sizes 28 --out $ICONS/keyboardIcons.h
gen --library lucide --manifest $ICONS/libraryIcons.manifest --sizes 32 --out $ICONS/libraryIcons.h
gen --library lucide --manifest $ICONS/listIcons.manifest --sizes 24,32 --out $ICONS/listIcons.h
gen --library orbitink --manifest $ICONS/orbitInkCoverIcons.manifest --sizes 14 --out $ICONS/orbitInkCoverIcons.h
gen --library orbitink --manifest $ICONS/orbitInkIcons.manifest --sizes 27 --out $ICONS/orbitInkIcons.h
gen --library orbitink --manifest $ICONS/orbitInkLargeIcons.manifest --sizes 38 --out $ICONS/orbitInkLargeIcons.h
gen --library orbitink --manifest $ICONS/orbitInkSmallIcons.manifest --sizes 23 --out $ICONS/orbitInkSmallIcons.h
gen --library metalio --levels --manifest $ICONS/metalioIcons.manifest --sizes 23,27,34 --out $ICONS/metalioIcons.h
gen --library metalio --levels --manifest $ICONS/metalioBarIcons.manifest --sizes 25,32 --out $ICONS/metalioBarIcons.h
gen --library metalio --levels --manifest $ICONS/metalioLargeIcons.manifest --sizes 48 --out $ICONS/metalioLargeIcons.h
gen --library metalio --levels --manifest $ICONS/metalioCoverIcons.manifest --sizes 146,66,50,33,19,15 --out $ICONS/metalioCoverIcons.h
gen --library tabler --manifest $ICONS/readingStatsIcons.manifest --sizes 24,32 --stroke-width 1.25 --out $ICONS/readingStatsIcons.h
gen --library lucide --manifest $ICONS/selectionIcons.manifest --sizes 24 --stroke-width 2.5 --out $ICONS/selectionIcons.h
gen --library tabler --manifest $ICONS/syncIcons.manifest --sizes 32 --out $ICONS/syncIcons.h
gen --library tabler-filled --manifest $ICONS/tablerFilledIcons.manifest --sizes 28 --out $ICONS/tablerFilledIcons.h
gen --library tabler-filled --manifest $ICONS/tablerIcons.manifest --sizes 24 --out $ICONS/tablerIcons.h
gen --library lucide --manifest $ICONS/touchHeaderIcons.manifest --sizes 32 --stroke-width 3 --out $ICONS/touchHeaderIcons.h
gen --library tabler --manifest $ICONS/touchscreenStateIcons.manifest --sizes 24 --out $ICONS/touchscreenStateIcons.h

CLANG_FORMAT_BIN="${CLANG_FORMAT:-clang-format}"
"$CLANG_FORMAT_BIN" -i $ICONS/*Icons*.h
