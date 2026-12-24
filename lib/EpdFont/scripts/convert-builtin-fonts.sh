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

READING_FONT_SIZES=(10 12 14 16)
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
    font_path="../builtinFonts/source/Inter/Inter-${style}.ttf"
    hebrew_path="../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-${style}.ttf"
    arabic_path="../builtinFonts/source/NotoSansArabic/NotoSansArabic-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $size $font_path $hebrew_path $arabic_path \
      --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
      "${UI_RENDER_ARGS[@]}" > $output_path
    echo "Generated $output_path"
  done
done

# Small UI Font - Inter Medium
# At 8 pt (the EEGO A4's small text), hinted Inter Regular stems land on 1 px and read
# too light at 238 ppi; Inter Medium (same version, same character set) keeps them at a
# steady 2 px. The face keeps the inter_8_regular name: it is the "regular" small font.

python fontconvert.py inter_8_regular 8 \
  ../builtinFonts/source/Inter/Inter-Medium.ttf \
  ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-Regular.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Regular.ttf \
  --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
  "${UI_RENDER_ARGS[@]}" > ../builtinFonts/inter_8_regular.h

# Its bold: the labels of buttons and links.
python fontconvert.py inter_8_bold 8 \
  ../builtinFonts/source/Inter/Inter-Bold.ttf \
  ../builtinFonts/source/IBMPlexSansHebrew/IBMPlexSansHebrew-Bold.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Bold.ttf \
  --additional-intervals 0x05D0,0x05EA "${AZERBAIJANI_INTERVALS[@]}" "${ARABIC_INTERVALS[@]}" \
  "${UI_RENDER_ARGS[@]}" > ../builtinFonts/inter_8_bold.h

# Metalio E-Ink 4 Plus (297 ppi): its own pair of faces, Instrument Sans for the interface
# and Newsreader for headings, book titles and figures. Both sources are variable fonts:
# each weight is instanced into a temporary file first. Latin first; Inter follows for the
# Cyrillic and the few signs Instrument Sans lacks (the default intervals).
instance_dir=$(mktemp -d)
INSTRUMENT="../builtinFonts/source/InstrumentSans/InstrumentSans-Variable.ttf"
NEWSREADER="../builtinFonts/source/Newsreader/Newsreader-Variable.ttf"
instance_font() {  # <source> <output name> <axis=value>...
  fonttools varLib.instancer "$1" "${@:3}" -o "$instance_dir/$2.ttf" --quiet
}
instance_font "$INSTRUMENT" instrument_regular wght=500 wdth=100
instance_font "$INSTRUMENT" instrument_bold wght=700 wdth=100
instance_font "$NEWSREADER" newsreader_heading wght=680 opsz=48
instance_font "$NEWSREADER" newsreader_title wght=700 opsz=28
instance_font "$NEWSREADER" newsreader_text wght=455 opsz=16
instance_font "$NEWSREADER" newsreader_digits wght=455 opsz=72
# Without Inter's kerning: with both, the classes pass the 255 a uint8_t holds.
for style in Regular Bold; do
  pyftsubset ../builtinFonts/source/Inter/Inter-${style}.ttf --unicodes="*" --layout-features="" \
    --output-file="$instance_dir/inter_${style}.ttf"
done
for size in 11 13 15; do
  for style in Regular Bold; do
    font_name="instrument_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    python fontconvert.py $font_name $size "$instance_dir/instrument_$(echo $style | tr '[:upper:]' '[:lower:]').ttf" \
      "$instance_dir/inter_${style}.ttf" "${UI_RENDER_ARGS[@]}" > ../builtinFonts/${font_name}.h
  done
done

# OrbitInk R3 fonts: Inter Bold with Basic Latin, Latin-1, the French ligatures, the
# dashes, quotes, bullet and ellipsis (U+2010-2026), the guillemets and the narrow no-break
# space. Keep in step with
# lib/EpdFont/DisplayCharset.h.
#  - display: the screens' titles and big numbers (R3 40 px em), 19 pt on the EEGO A4 and
#    24 pt in Newsreader on the Metalio (same physical size at 297 ppi). Tabular figures (Inter's tnum),
#    so a number keeps its width as its digits change.
#  - title: the beta.4 book-title role (design-system.md), ChareInk7 Bold, 14 pt on the A4,
#    Newsreader Bold 18 pt on the Metalio; Latin only like the heading, callers fall back to UI_12 bold.
LATIN_TITLE_INTERVALS=(
  --no-default-intervals --additional-intervals 0x20,0x7E --additional-intervals 0xA0,0xFF
  --additional-intervals 0x152,0x153 --additional-intervals 0x2010,0x2026 --additional-intervals 0x2039,0x203A
  --additional-intervals 0x202F,0x202F
)
tabular_inter=$(mktemp --suffix=.ttf)
python freeze_tabular_figures.py ../builtinFonts/source/Inter/Inter-Bold.ttf "$tabular_inter"
python fontconvert.py display_19_bold 19 "$tabular_inter" "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/display_19_bold.h
rm -f "$tabular_inter"
python freeze_tabular_figures.py "$instance_dir/newsreader_heading.ttf" "$instance_dir/newsreader_figures.ttf"
# ChareInk7 Bold, the A4's serif, supplies the narrow no-break space Newsreader lacks.
CHAREINK_BOLD="../builtinFonts/source/ChareInk7/ChareInk7-Bold.ttf"
python fontconvert.py display_24_bold 24 "$instance_dir/newsreader_figures.ttf" "$CHAREINK_BOLD" \
  "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" > ../builtinFonts/display_24_bold.h
python fontconvert.py title_14_bold 14 "$CHAREINK_BOLD" "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/title_14_bold.h
python fontconvert.py title_18_bold 18 "$instance_dir/newsreader_title.ttf" "$CHAREINK_BOLD" \
  "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" > ../builtinFonts/title_18_bold.h

# OrbitInk Home serif (beta.4): ChareInk7 (Charter, OFL), the same Latin range as the
# display fonts. Bold for headings (19 pt on the A4; Newsreader 26 pt on the Metalio).
python fontconvert.py serif_19_bold 19 "$CHAREINK_BOLD" "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/serif_19_bold.h
python fontconvert.py serif_26_bold 26 "$instance_dir/newsreader_heading.ttf" "$CHAREINK_BOLD" \
  "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" > ../builtinFonts/serif_26_bold.h
# Book titles in the Metalio's lists and covers.
python fontconvert.py serif_14_bold 14 "$instance_dir/newsreader_title.ttf" "$CHAREINK_BOLD" \
  "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" > ../builtinFonts/serif_14_bold.h
# The synopsis on the Metalio's book sheet: the regular style of that family.
python fontconvert.py serif_15_regular 15 "$instance_dir/newsreader_text.ttf" \
  ../builtinFonts/source/ChareInk7/ChareInk7-Regular.ttf "${LATIN_TITLE_INTERVALS[@]}" "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/serif_15_regular.h

# Big serif day number (Stats and the Agenda sleep screen): digits only, ChareInk7
# Regular 80 pt on the A4 and Newsreader 112 pt on the Metalio. Keep the size under 128 pt: the font's
# advanceY is a uint8_t and a larger line height does not fit.
python fontconvert.py serif_digits_80 80 ../builtinFonts/source/ChareInk7/ChareInk7-Regular.ttf \
  --no-default-intervals --additional-intervals 0x30,0x39 "${UI_RENDER_ARGS[@]}" > ../builtinFonts/serif_digits_80.h
python fontconvert.py serif_digits_112 112 "$instance_dir/newsreader_digits.ttf" \
  --no-default-intervals --additional-intervals 0x30,0x39 "${UI_RENDER_ARGS[@]}" > ../builtinFonts/serif_digits_112.h
# The bold of that family on the Metalio: My reading's total, a duration ("5 h 25", "46 min").
python fontconvert.py serif_digits_44_bold 44 "$instance_dir/newsreader_heading.ttf" \
  --no-default-intervals --additional-intervals 0x20,0x20 --additional-intervals 0x30,0x39 \
  --additional-intervals 0x68,0x69 --additional-intervals 0x6D,0x6E "${UI_RENDER_ARGS[@]}" \
  > ../builtinFonts/serif_digits_44_bold.h
rm -rf "$instance_dir"

# Shared fixed-size UI symbols, same 1-bit method as the UI text.
bash ./generate-ui-symbols.sh

echo ""
echo "Running compression verification..."
python verify_compression.py ../builtinFonts/
