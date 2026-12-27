#!/bin/bash

set -e

cd "$(dirname "$0")"

case "${1:-}" in
  ""|--ui-only) ;;
  *) echo "Usage: $0 [--ui-only]" >&2; exit 2 ;;
esac

SYMBOLS_FONT="../builtinFonts/source/NotoSymbols/NotoSansSymbols-Regular.ttf"
PHM_FONT="../builtinFonts/source/NotoSansCJKsc/NotoSansCJKsc-Regular.otf"

# Additional Unicode intervals to include beyond the default Latin/Cyrillic/math set.
# 0x2669-0x266F: Music notes and accidentals (♩♪♫♬♭♮♯)
# 0x03BB: Greek lambda (λ)
# 0x0410-0x0414, 0x0418, 0x041B, 0x041D-0x0423, 0x0425, 0x0427,
# 0x042B-0x042C, 0x042E-0x0432, 0x0434-0x0435, 0x0437, 0x043A,
# 0x043D-0x043E, 0x0440, 0x0442, 0x0446, 0x044C, 0x044E: Cyrillic subset
# 0x2113: Script small l (ℓ)
COMMON_FALLBACK_INTERVALS=(
  --additional-intervals 0x03BB,0x03BB
  --additional-intervals 0x0410,0x0414
  --additional-intervals 0x0418,0x0418
  --additional-intervals 0x041B,0x041B
  --additional-intervals 0x041D,0x0423
  --additional-intervals 0x0425,0x0425
  --additional-intervals 0x0427,0x0427
  --additional-intervals 0x042B,0x042C
  --additional-intervals 0x042E,0x0432
  --additional-intervals 0x0434,0x0435
  --additional-intervals 0x0437,0x0437
  --additional-intervals 0x043A,0x043A
  --additional-intervals 0x043D,0x043E
  --additional-intervals 0x0440,0x0440
  --additional-intervals 0x0442,0x0442
  --additional-intervals 0x0446,0x0446
  --additional-intervals 0x044C,0x044C
  --additional-intervals 0x044E,0x044E
  --additional-intervals 0x2113,0x2113
)

MUSIC_SYMBOL_INTERVALS=(
  --additional-intervals 0x2669,0x266F
)

READING_FALLBACK_INTERVALS=(
  "${COMMON_FALLBACK_INTERVALS[@]}"
  "${MUSIC_SYMBOL_INTERVALS[@]}"
)

# CJK for PHM
PHM_INTERVALS=(
  --additional-intervals 0x4F1A,0x4F1A
  --additional-intervals 0x53BB,0x53BB
  --additional-intervals 0x5458,0x5458
  --additional-intervals 0x59DA,0x59DA
  --additional-intervals 0x5B98,0x5B98
  --additional-intervals 0x5BA4,0x5BA4
  --additional-intervals 0x5E26,0x5E26
  --additional-intervals 0x6211,0x6211
  --additional-intervals 0x62C9,0x62C9
  --additional-intervals 0x653E,0x653E
  --additional-intervals 0x6746,0x677F
  --additional-intervals 0x7532,0x7532
  --additional-intervals 0x7684,0x7684
  --additional-intervals 0x8BAE,0x8BAE
  --additional-intervals 0x8BF7,0x8BF7
  --additional-intervals 0x91CA,0x91CA
)

CHAREINK_FALLBACK_RANGES=(
  0x03BB,0x03BB
  0x0410,0x0414
  0x0418,0x0418
  0x041B,0x041B
  0x041D,0x0423
  0x0425,0x0425
  0x0427,0x0427
  0x042B,0x042C
  0x042E,0x0432
  0x0434,0x0435
  0x0437,0x0437
  0x043A,0x043A
  0x043D,0x043E
  0x0440,0x0440
  0x0442,0x0442
  0x0446,0x0446
  0x044C,0x044C
  0x044E,0x044E
  0x2113,0x2113
)

SYMBOL_FALLBACK_RANGES=(
  0x2669,0x266F
)

# CJK for PHM
PHM_FALLBACK_RANGES=(
  0x4F1A,0x4F1A
  0x53BB,0x53BB
  0x5458,0x5458
  0x59DA,0x59DA
  0x5B98,0x5B98
  0x5BA4,0x5BA4
  0x5E26,0x5E26
  0x6211,0x6211
  0x62C9,0x62C9
  0x653E,0x653E
  0x6746,0x677F
  0x7532,0x7532
  0x7684,0x7684
  0x8BAE,0x8BAE
  0x8BF7,0x8BF7
  0x91CA,0x91CA
)

# The reader draws outlines. Only the 12 pt faces remain: build-scalable-fonts.py reads the
# outlines' character set from them, and the simulator checks 2-bit text with one.
READING_FONT_SIZES=(12)
READING_FONT_STYLES=("Regular" "Bold" "Italic" "BoldItalic")
READING_FONT_RENDER_ARGS=(--2bit --compress --pnum --darken-aa --zopfli)

font_include_args() {
  local face_index="$1"
  shift
  for range in "$@"; do
    printf '%s\n' --font-include-intervals "${face_index}:${range}"
  done
}

generate_family() {
  local family_name="$1"
  local source_dir="$2"
  local source_prefix="$3"
  local use_chareink_common_fallback="$4"

  for size in ${READING_FONT_SIZES[@]}; do
    for style in ${READING_FONT_STYLES[@]}; do
      local style_lower
      style_lower="$(echo $style | tr '[:upper:]' '[:lower:]')"
      local font_name="${family_name}_${size}_${style_lower}"
      local font_path="../builtinFonts/source/${source_dir}/${source_prefix}-${style}.ttf"
      local output_path="../builtinFonts/${font_name}.h"
      local font_stack=("$font_path")
      local interval_args=("${READING_FALLBACK_INTERVALS[@]}")
      local include_args=()

      if [[ "$use_chareink_common_fallback" == "yes" ]]; then
        font_stack+=("../builtinFonts/source/ChareInk7/ChareInk7-${style}.ttf")
        include_args+=($(font_include_args $(( ${#font_stack[@]} - 1 )) "${CHAREINK_FALLBACK_RANGES[@]}"))
      fi
      font_stack+=("$SYMBOLS_FONT")
      include_args+=($(font_include_args $(( ${#font_stack[@]} - 1 )) "${SYMBOL_FALLBACK_RANGES[@]}"))

      if [[ "$style" == "Regular" ]]; then
        interval_args+=("${PHM_INTERVALS[@]}")
        font_stack+=("$PHM_FONT")
        include_args+=($(font_include_args $(( ${#font_stack[@]} - 1 )) "${PHM_FALLBACK_RANGES[@]}"))
      fi

      python fontconvert.py $font_name $size "${font_stack[@]}" "${interval_args[@]}" "${include_args[@]}" "${READING_FONT_RENDER_ARGS[@]}" > $output_path
      echo "Generated $output_path"
    done
  done
}

generate_reading_fonts() {
  echo "Generating built-in reading fonts..."
  generate_family lexenddeca LexendDeca LexendDeca yes
  generate_family bitter Bitter Bitter yes
  echo ""
  echo "Built-in reading fonts complete."
  echo ""
}

if [[ "${1:-}" != "--ui-only" ]]; then
  # Built-in reader fonts retain the PHM fallback ranges, but exclude emoticons.
  generate_reading_fonts
fi

# UI fonts - 1-bit rendering method (beta.4 font-rendering audit)
# Inter 4.001 ships without TrueType hinting instructions, so a plain FreeType render
# leaves the stems on fractional pixels; the historical 1-bit cutoff (coverage >= 2/15,
# about 12%) then turns every grey edge into ink, giving 2-3 px stems and about 40%
# extra ink at UI sizes. Every UI face below therefore uses:
#  - FreeType's auto-hinter in light mode: stems, x-height and baseline snap to the
#    pixel grid vertically; horizontal shapes and the designed (unhinted) advances
#    are kept, so spacing does not drift;
#  - a 40% coverage cutoff (6/15) for the 1-bit conversion.
# The reading fonts (2-bit, above) are not affected.
UI_RENDER_ARGS=(--force-autohint --light-hinting --mono-threshold 6)

# UI Font - Inter

UI_FONT_SIZES=(10 12)
UI_FONT_STYLES=("Regular" "Bold")
# Interface v10 in native pixels, at fontconvert.py's 150 dpi: 17, 21 and 25 px of Inter Medium
# and Bold, 29 and 40 px of ChareInk7 Bold. The faces keep the names of their nearest point size.
UI_PX_17=8.16
UI_PX_21=10.08
UI_PX_25=12
UI_PX_29=13.92
UI_PX_40=19.2
# Azerbaijani schwa lies outside the default Latin ranges. Only the UI stack
# needs this extra coverage; leave the built-in reading fonts unchanged.
AZERBAIJANI_INTERVALS=(
  --additional-intervals 0x018F,0x018F
  --additional-intervals 0x0259,0x0259
)

# Arabic glyphs for UI text (menus, file browser titles). The built-in fonts
# must cover the *output* of MiniBidi's do_shape() — contextual presentation
# forms — not base letters, or shaped UI text silently drops glyphs.
# Curated for firmware-size budget: core Arabic (Presentation Forms-B,
# incl. the Lam-Alef ligature forms) plus the Farsi/Urdu extra letters'
# Presentation Forms-A blocks, the few characters shaping leaves at their
# base codepoint, Arabic punctuation, both digit sets, and marks used by the
# shipped Persian UI. Additional harakat and Sindhi/Pashto/Kurdish forms
# remain in the SD-card reading fonts.
ARABIC_INTERVALS=(
  --additional-intervals 0x060C,0x060C  # Arabic comma
  --additional-intervals 0x061B,0x061B  # Arabic semicolon
  --additional-intervals 0x061F,0x061F  # Arabic question mark
  --additional-intervals 0x0621,0x0621  # hamza (non-joining, never shaped)
  --additional-intervals 0x0640,0x0640  # tatweel
  --additional-intervals 0x064B,0x064B  # fathatan
  --additional-intervals 0x0650,0x0650  # kasra
  --additional-intervals 0x0654,0x0654  # combining hamza above (Persian)
  --additional-intervals 0x0660,0x0669  # Arabic-Indic digits
  --additional-intervals 0x066A,0x066A  # Arabic percent sign
  --additional-intervals 0x06BA,0x06BA  # noon ghunna base (initial/medial keep base cp)
  --additional-intervals 0x06D4,0x06D4  # Urdu full stop
  --additional-intervals 0x06F0,0x06F9  # extended Arabic-Indic digits (Farsi/Urdu)
  --additional-intervals 0xFB56,0xFB59  # peh (Farsi)
  --additional-intervals 0xFB66,0xFB69  # tteh (Urdu)
  --additional-intervals 0xFB7A,0xFB7D  # tcheh (Farsi)
  --additional-intervals 0xFB88,0xFB95  # ddal, jeh, rreh (Urdu), keheh, gaf (Farsi/Urdu)
  --additional-intervals 0xFB9E,0xFB9F  # noon ghunna isolated/final (Urdu)
  --additional-intervals 0xFBA6,0xFBB1  # heh goal, heh doachashmee, yeh barree(+hamza) (Urdu)
  --additional-intervals 0xFBFC,0xFBFF  # farsi yeh (Farsi/Urdu)
  --additional-intervals 0xFE80,0xFEFC  # Presentation Forms-B: core Arabic + Lam-Alef
)

for size in ${UI_FONT_SIZES[@]}; do
  for style in ${UI_FONT_STYLES[@]}; do
    font_name="inter_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/Inter/Inter-${style/Regular/Medium}.ttf"
    font_size=$([[ $size == 10 ]] && echo $UI_PX_21 || echo $UI_PX_25)
    hebrew_path="../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-${style}.ttf"
    arabic_path="../builtinFonts/source/NotoSansArabic/NotoSansArabic-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $font_size $font_path $hebrew_path $arabic_path \
      --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
      "${UI_RENDER_ARGS[@]}" > $output_path
    echo "Generated $output_path"
  done
done

# Small UI Font - Inter Medium
# In 17 px (the EEGO A4's small text), hinted Inter Regular stems land on 1 px and read
# too light at 238 ppi; Inter Medium (same version, same character set) keeps them at a
# steady 2 px. The faces keep the "regular" name: it is their role.

python fontconvert.py inter_8_regular $UI_PX_17 \
  ../builtinFonts/source/Inter/Inter-Medium.ttf \
  ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-Regular.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Regular.ttf \
  --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
  "${UI_RENDER_ARGS[@]}" > ../builtinFonts/inter_8_regular.h

# Its bold: the labels of buttons and links.
python fontconvert.py inter_8_bold $UI_PX_17 \
  ../builtinFonts/source/Inter/Inter-Bold.ttf \
  ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-Bold.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Bold.ttf \
  --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
  "${UI_RENDER_ARGS[@]}" > ../builtinFonts/inter_8_bold.h

# Metalio E-Ink 4 Plus (297 ppi): its interface is drawn from the outlines of
# lib/EpdFont/scalableFonts/interface (build-interface-outlines.py). This bitmap face replaces
# them when they cannot be opened. Inter follows for the Cyrillic and the few signs Instrument
# Sans lacks, without its kerning: with both, the classes pass the 255 a uint8_t holds.
instance_dir=$(mktemp -d)
fonttools varLib.instancer ../builtinFonts/source/InstrumentSans/InstrumentSans-Variable.ttf wght=500 wdth=100 \
  -o "$instance_dir/instrument_regular.ttf" --quiet
pyftsubset ../builtinFonts/source/Inter/Inter-Regular.ttf --unicodes="*" --layout-features="" \
  --output-file="$instance_dir/inter_Regular.ttf"
python fontconvert.py instrument_13_regular 13 "$instance_dir/instrument_regular.ttf" "$instance_dir/inter_Regular.ttf" \
  "${UI_RENDER_ARGS[@]}" > ../builtinFonts/instrument_13_regular.h
rm -rf "$instance_dir"

# OrbitInk R3 fonts: Inter Bold with Basic Latin, Latin-1, the French ligatures, the
# dashes, quotes, bullet and ellipsis (U+2010-2026), the guillemets and the narrow no-break
# space. Keep in step with
# lib/EpdFont/DisplayCharset.h.
#  - display: the screens' titles and big numbers (R3 40 px em), 19 pt on the
#    EEGO A4. Tabular figures (Inter's tnum),
#    so a number keeps its width as its digits change.
#  - title: the beta.4 book-title role (design-system.md), ChareInk7 Bold, 14 pt;
#    Latin only like the heading, callers fall back to UI_12 bold.
LATIN_TITLE_INTERVALS=(
  --no-default-intervals --additional-intervals 0x20,0x7E --additional-intervals 0xA0,0xFF
  --additional-intervals 0x152,0x153 --additional-intervals 0x2010,0x2026 --additional-intervals 0x2039,0x203A
  --additional-intervals 0x202F,0x202F
)
tabular_inter=$(mktemp --suffix=.ttf)
python freeze_tabular_figures.py ../builtinFonts/source/Inter/Inter-Bold.ttf "$tabular_inter"
python fontconvert.py display_19_bold $UI_PX_40 "$tabular_inter" "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/display_19_bold.h
rm -f "$tabular_inter"
CHAREINK_BOLD="../builtinFonts/source/ChareInk7/ChareInk7-Bold.ttf"
python fontconvert.py title_14_bold $UI_PX_29 "$CHAREINK_BOLD" --tracking -0.5 "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/title_14_bold.h

# OrbitInk Home serif (beta.4): ChareInk7 (Charter, OFL), the same Latin range as the
# display fonts. Bold for headings, 19 pt.
python fontconvert.py serif_19_bold $UI_PX_40 "$CHAREINK_BOLD" --tracking -0.7 "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/serif_19_bold.h

# Big serif day number (Stats and the Agenda sleep screen): digits only, ChareInk7
# Regular 80 pt. Keep the size under 128 pt: the font's
# advanceY is a uint8_t and a larger line height does not fit.
python fontconvert.py serif_digits_80 80 ../builtinFonts/source/ChareInk7/ChareInk7-Regular.ttf \
  --no-default-intervals --additional-intervals 0x30,0x39 "${UI_RENDER_ARGS[@]}" > ../builtinFonts/serif_digits_80.h

# "No cover" on a missing cover of the EEGO A4: Inter Bold in 11.5 px, Latin letters.
python fontconvert.py caption_5_bold 5.5 ../builtinFonts/source/Inter/Inter-Bold.ttf \
  --no-default-intervals --additional-intervals 0x20,0x7E --additional-intervals 0xC0,0xFF "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/caption_5_bold.h

# Shared fixed-size UI symbols, same 1-bit method as the UI text.
bash ./generate-ui-symbols.sh

echo ""
echo "Running compression verification..."
python verify_compression.py ../builtinFonts/
