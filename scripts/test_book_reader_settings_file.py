#!/usr/bin/env python3
"""Pin the per-book reader settings file (reader_settings.bin) before it leaves the reader.

This compiles the production code of the EPUB
reader -- the reader_settings.bin reader and writer, the per-field override masks
and the settings capture/apply helpers -- against small host fixtures: an in-memory
SD card and a settings object whose fields are copied from src/CrossPointSettings.h.

The program loads one file of every format version (1 to 17), truncated and
damaged copies, and the files the current code writes, and prints everything it
reads back. The output must match test_book_reader_settings_file.expected byte for
byte: an extraction of this code that changes any decoded field, any written byte
or any migration fails here. Run with --update only for an intended format change.
"""

from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
MODULE_H = ROOT / "src/activities/reader/BookReaderSettingsFile.h"
MODULE = ROOT / "src/activities/reader/BookReaderSettingsFile.cpp"
SETTINGS_H = ROOT / "src/CrossPointSettings.h"
EXPECTED = Path(__file__).with_suffix(".expected")

SETTINGS_FIELDS = (
    "fontFamily readerFontPointSize lineHeightPercent wordSpacing characterSpacing orientation "
    "screenMarginVertical screenMarginHorizontal publisherPageNumbers paragraphAlignment embeddedStyle "
    "publisherFonts hyphenationEnabled textAntiAliasing twoToneTextAA textDarkness ruledLines imageRendering "
    "imageGrayscale extraParagraphSpacing forceParagraphIndents focusReadingEnabled guideReadingEnabled "
    "epubRenderMode indexingMethod sdFontFamilyName dictionarySdFontFamilyName dictionaryFontPointSize"
).split()


def without_includes(source):
    return "\n".join(line for line in source.splitlines() if not line.startswith(("#include", "#pragma once")))


def braced(source, marker):
    start = source.index(marker)
    depth, end = 0, source.index("{", start)
    while True:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
        if depth == 0:
            return source[start:end] + ";\n" if source[end : end + 1] == ";" else source[start:end] + "\n"


def settings_fields():
    header = SETTINGS_H.read_text()
    lines = []
    for name in SETTINGS_FIELDS:
        m = re.search(rf"^\s+(uint8_t|char) {name}(\[[^\]]*\])? = [^;]*;", header, re.M)
        if not m:
            sys.exit(f"field {name} not found in {SETTINGS_H}")
        lines.append("  " + m.group(0).strip())
    return "\n".join(lines)


def settings_constant(name):
    header = SETTINGS_H.read_text()
    m = re.search(rf"static constexpr uint8_t {name} = (\d+);", header)
    if not m:
        sys.exit(f"constant {name} not found in {SETTINGS_H}")
    return m.group(1)


def enum_count(enum_name):
    header = SETTINGS_H.read_text()
    body = header[header.index(f"enum {enum_name}") :]
    body = body[body.index("{") + 1 : body.index("}")]
    body = "\n".join(line.split("//")[0] for line in body.splitlines())
    names = [part.split("=")[0].strip() for part in body.split(",")]
    return [n for n in names if n].index(f"{enum_name}_COUNT")


def fixtures():
    settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
    font_point = braced(settings_cpp, "uint8_t CrossPointSettings::getReaderFontPointSize(")
    line_height = braced(settings_cpp, "uint8_t CrossPointSettings::clampedLineHeightPercent(")
    return rf'''
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include "Epub/EpubRenderMode.h"
#define LOG_DBG(...) ((void)0)
#define LOG_ERR(...) ((void)0)
enum class PublisherFonts : uint8_t {{ Off, Accents, All }};

struct CrossPointSettings {{
  enum FONT_FAMILY {{ LEXENDDECA = 0, BITTER = 1, FONT_FAMILY_COUNT = {enum_count("FONT_FAMILY")} }};
  enum ORIENTATION {{ PORTRAIT = 0, ORIENTATION_COUNT = {enum_count("ORIENTATION")} }};
  enum PARAGRAPH_ALIGNMENT {{ JUSTIFIED = 0, PARAGRAPH_ALIGNMENT_COUNT = {enum_count("PARAGRAPH_ALIGNMENT")} }};
  enum IMAGE_RENDERING {{ IMAGES_DISPLAY = 0, IMAGE_RENDERING_COUNT = {enum_count("IMAGE_RENDERING")} }};
  enum INDEXING_METHOD {{ INDEXING_INCREMENTAL = 0, INDEXING_FULL_SECTION = 1, INDEXING_METHOD_COUNT = {enum_count("INDEXING_METHOD")} }};
  enum FONT_SIZE {{ TINY = 0, SMALL = 1, MEDIUM = 2, LARGE = 3, FONT_SIZE_COUNT }};
  enum WordHoldAction : uint8_t {{ WORD_HOLD_LOOKUP, WORD_HOLD_CLIP, WORD_HOLD_ASK }};
  static constexpr uint8_t WORD_HOLD_USE_GLOBAL = {settings_constant("WORD_HOLD_USE_GLOBAL")};
  static constexpr uint8_t BUILTIN_FONT_COUNT = FONT_FAMILY_COUNT;
  static constexpr uint8_t MIN_READER_FONT_POINT_SIZE = {settings_constant("MIN_READER_FONT_POINT_SIZE")};
  static constexpr uint8_t MIN_LINE_HEIGHT_PERCENT = {settings_constant("MIN_LINE_HEIGHT_PERCENT")};
  static constexpr uint8_t MAX_LINE_HEIGHT_PERCENT = {settings_constant("MAX_LINE_HEIGHT_PERCENT")};
  static constexpr uint8_t MIN_SCREEN_MARGIN = {settings_constant("MIN_SCREEN_MARGIN")};
  static constexpr uint8_t MAX_SCREEN_MARGIN = {settings_constant("MAX_SCREEN_MARGIN")};
  static constexpr uint8_t MAX_WORD_SPACING = 8;  // WordSpacing::MAX_VALUE
  static constexpr uint8_t MAX_CHARACTER_SPACING = {settings_constant("MAX_CHARACTER_SPACING")};
  static uint8_t defaultIndexingMethod() {{ return INDEXING_FULL_SECTION; }}
  static uint8_t getReaderFontPointSize(FONT_SIZE size);
  static uint8_t clampedLineHeightPercent(uint8_t value);
{settings_fields()}
}};
{font_point}
{line_height}
CrossPointSettings SETTINGS;

struct {{
  uint8_t resolveLegacySizeStep(const char*, uint8_t step) {{ return static_cast<uint8_t>(100 + step); }}
}} sdFontSystem;

// In-memory SD card.
std::map<std::string, std::string> FILES;
struct FsFile {{
  std::string path;
  size_t pos = 0;
  size_t size() const {{ return FILES[path].size(); }}
  int read(void* out, size_t size) {{
    extern bool FAIL_READS;
    if (FAIL_READS) return -1;
    const std::string& data = FILES[path];
    const size_t n = std::min(size, data.size() - std::min(pos, data.size()));
    std::memcpy(out, data.data() + pos, n);
    pos += n;
    return static_cast<int>(n);
  }}
  void close() {{}}
}};
bool FAIL_OPENS = false;
bool FAIL_READS = false;
struct {{
  bool openFileForRead(const char*, const std::string& path, FsFile& file) {{
    if (FAIL_OPENS || !FILES.count(path)) return false;
    file = FsFile{{path}};
    return true;
  }}
  bool exists(const char* path) {{ return FILES.count(path) != 0; }}
}} Storage;
// The real one is covered by test/pxc_v2: a power cut leaves the old or the new record.
namespace OwnedFileSwap {{
bool recover(const std::string&) {{ return true; }}
bool save(const char*, const std::string& path, const uint8_t* data, size_t length) {{
  FILES[path].assign(reinterpret_cast<const char*>(data), length);
  return true;
}}
}}  // namespace OwnedFileSwap

{without_includes(MODULE_H.read_text())}
{without_includes(MODULE.read_text())}
using namespace BookReaderSettingsFile;
'''


CASES = r'''
// ---- File builder: the byte layout each version was written with.
struct Bytes {
  std::string s;
  void u8(uint8_t v) { s.push_back(static_cast<char>(v)); }
  void u16(uint16_t v) { u8(v & 0xFF); u8(v >> 8); }
  void u32(uint32_t v) { u16(v & 0xFFFF); u16(v >> 16); }
  void name(const char* text) { char buf[64] = {}; std::strncpy(buf, text, 63); s.append(buf, 64); }
};

std::string versionFile(const int v, const uint8_t flags, const uint32_t mask) {
  Bytes b;
  b.u8(v);
  if (v == 1) { b.u16(45); return b.s; }
  b.u8(flags); b.u16(200); b.u8(1);                 // auto page turn 200 s (clamped), render mode Balanced
  b.u8(1); b.u8(5); b.u8(150);                      // font family, legacy size 5 (< 8), line height
  if (v >= 3) b.u8(7);                              // word spacing
  b.u8(2);                                          // orientation
  if (v >= 8) { b.u8(20); b.u8(30); } else b.u8(25);  // margins
  b.u8(1); b.u8(3); b.u8(0); b.u8(1); b.u8(0);      // page numbers, alignment, style, hyphenation, AA
  if (v <= 8) b.u8(1);                              // legacy per-book dark mode, discarded
  b.u8(2); b.u8(0); b.u8(1); b.u8(1); b.u8(1);      // images, extra spacing, indents, focus, guide
  b.u8(9);                                          // snapshot render mode (invalid -> default)
  if (v >= 4) b.u8(0);                              // indexing method
  b.name(v >= 6 ? "Literata" : "");                // SD font family
  if (v >= 5) b.name("DictFont");
  if (v >= 7) b.u8(18);
  if (v >= 10) b.u32(mask);
  if (v >= 11) b.u8(0);                             // image grayscale
  if (v >= 12) b.u8(9);                             // character spacing
  if (v >= 13) b.u8(2);                             // publisher fonts
  if (v >= 14) b.u8(1);                             // text darkness
  if (v >= 15) b.u8(1);                             // two-tone AA
  if (v >= 16) b.u8(2);                             // ruled lines
  if (v >= 17) b.u8(1);                             // word hold action
  return b.s;
}

const char* statusName(ReadStatus s) {
  using S = ReadStatus;
  return s == S::Missing ? "missing" : s == S::Loaded ? "loaded" : s == S::Invalid ? "invalid" : "unreadable";
}

void dump(const char* label, const BookReaderSettingsData& d,
          ReadStatus status) {
  const auto& r = d.readerSettings;
  std::printf("%s: %s auto=%d/%u custom=%d mask=%08x safe=%d render=%d/%u dict=%d/%s/%u hold=%u\n", label,
              statusName(status), d.hasAutoPageTurnInterval, d.autoPageTurnSeconds, d.hasCustomReaderSettings,
              d.readerSettingsOverrideMask, d.hasSafeModeOverride, d.hasRenderModeOverride, d.renderMode,
              d.hasDictionaryFontOverride, d.dictionarySdFontFamilyName, d.dictionaryFontPointSize, d.wordHoldAction);
  std::printf("  snap ff=%u pt=%u lh=%u ws=%u cs=%u or=%u mv=%u mh=%u pn=%u al=%u es=%u pf=%u hy=%u aa=%u 2t=%u "
              "dk=%u rl=%u im=%u gr=%u xs=%u fi=%u fo=%u gu=%u rm=%u ix=%u sd=%s\n",
              r.fontFamily, r.readerFontPointSize, r.lineHeightPercent, r.wordSpacing, r.characterSpacing,
              r.orientation, r.screenMarginVertical, r.screenMarginHorizontal, r.publisherPageNumbers,
              r.paragraphAlignment, r.embeddedStyle, r.publisherFonts, r.hyphenationEnabled, r.textAntiAliasing,
              r.twoToneTextAA, r.textDarkness, r.ruledLines, r.imageRendering, r.imageGrayscale,
              r.extraParagraphSpacing, r.forceParagraphIndents, r.focusReadingEnabled, r.guideReadingEnabled,
              r.epubRenderMode, r.indexingMethod, r.sdFontFamilyName);
}

void hex(const char* label, const std::string& s) {
  std::printf("%s (%zu bytes):", label, s.size());
  for (unsigned char c : s) std::printf(" %02x", c);
  std::printf("\n");
}

int main() {
  const std::string cache = "/cache";
  const std::string path = cache + READER_SETTINGS_FILE_NAME;
  using Status = ReadStatus;
  auto load = [&](const char* label) {
    Status status = Status::Loaded;
    const auto data = loadBookReaderSettingsFile(SETTINGS, cache, &status);
    dump(label, data, status);
    return data;
  };
  std::strcpy(SETTINGS.dictionarySdFontFamilyName, "GlobalDict");
  SETTINGS.dictionaryFontPointSize = 11;

  FILES.clear();
  load("missing");

  // Every version, with all flags; masks name every field the version can carry.
  constexpr uint8_t ALL_FLAGS = 0x1F;
  for (int v = 1; v <= 17; ++v) {
    const uint32_t mask = v == 10 ? 0x0007FFFF : v == 11 ? 0x000FFFFF : v == 12 ? 0x001FFFFF : v == 13 ? 0x003FFFFF
                        : v == 14 ? 0x007FFFFF : v == 15 ? 0x00FFFFFF : 0x01FFFFFF;
    char label[32];
    std::snprintf(label, sizeof(label), "v%d", v);
    FILES[path] = versionFile(v, ALL_FLAGS, mask);
    load(label);
    // Truncated by one byte: defaults, never a half-read record.
    std::snprintf(label, sizeof(label), "v%d truncated", v);
    FILES[path].pop_back();
    load(label);
  }
  // Partial masks: only the fields a book changed apply; version 10 moved its SD font bit.
  FILES[path] = versionFile(10, 0x01, (1U << 1) | (1U << 18));
  load("v10 font size + sd font bit 18");
  FILES[path] = versionFile(17, 0x01, (1U << 3) | (1U << 20) | (1U << 24));
  load("v17 word + character spacing + ruled lines");
  FILES[path] = versionFile(17, 0x00, 0);
  load("v17 no flags");
  // Damaged records.
  FILES[path] = versionFile(12, 0x01, 1U << 21);
  load("v12 mask bit beyond its version");
  FILES[path] = std::string(1, '\x12');
  load("unknown version 18");
  FILES[path] = std::string();
  load("empty file");
  {
    std::string bad = versionFile(14, 0x01, 1U << 22);
    bad[bad.size() - 1] = 3;  // text darkness 3 is out of range
    FILES[path] = bad;
    load("v14 text darkness out of range");
  }

  // What the current code writes.
  BookReaderSettingsData data;
  data.hasAutoPageTurnInterval = true;
  data.autoPageTurnSeconds = 2;  // clamped to the minimum
  data.readerSettingsOverrideMask = (1U << 0) | (1U << 3) | (1U << 19) | (1U << 24) | (1U << 30);
  data.hasRenderModeOverride = true;
  data.renderMode = 7;  // invalid -> default
  data.hasDictionaryFontOverride = true;
  std::strcpy(data.dictionarySdFontFamilyName, "Dict");
  data.dictionaryFontPointSize = 13;
  data.readerSettings.characterSpacing = 40;
  data.readerSettings.textDarkness = 9;
  data.readerSettings.ruledLines = 9;
  data.readerSettings.twoToneTextAA = 5;
  std::strcpy(data.readerSettings.sdFontFamilyName, "Serif");
  FILES.clear();
  assert(saveBookReaderSettingsFile(cache, data));
  hex("save without word hold", FILES[path]);
  load("reload without word hold");
  data.wordHoldAction = CrossPointSettings::WORD_HOLD_CLIP;
  assert(saveBookReaderSettingsFile(cache, data));
  hex("save with word hold", FILES[path]);
  load("reload with word hold");

  // Render mode and Safe Mode records written by the renderer's fallbacks.
  FILES.clear();
  assert(saveBookRenderModeForCache(SETTINGS, cache, 2));
  hex("render mode only", FILES[path]);
  SETTINGS.epubRenderMode = 2;
  assert(saveSafeModeReaderSettingsForCache(SETTINGS, cache));
  hex("safe mode after render mode", FILES[path]);
  load("reload safe mode");
  SETTINGS.epubRenderMode = 0;

  // A card error is not a missing record: nothing may be written over it.
  const std::string kept = FILES[path];
  for (bool* failure : {&FAIL_OPENS, &FAIL_READS}) {
    *failure = true;
    ReadStatus status;
    auto unread = loadBookReaderSettingsFile(SETTINGS, cache, &status);
    std::printf("card error: %s\n", statusName(status));
    assert(!saveBookReaderSettingsFile(cache, unread));
    assert(!saveBookRenderModeForCache(SETTINGS, cache, 1));
    assert(!saveSafeModeReaderSettingsForCache(SETTINGS, cache));
    *failure = false;
    assert(FILES[path] == kept);
  }
  assert(saveBookRenderModeForCache(SETTINGS, cache, 1));

  // Capture and apply: clamping, legacy sizes, the SD-family bit position.
  ReaderSettingsSnapshot in;
  in.readerFontPointSize = 2;
  in.lineHeightPercent = 250;
  in.wordSpacing = 50;
  in.screenMarginVertical = 1;
  in.orientation = 9;
  in.indexingMethod = 9;
  in.publisherFonts = 9;
  applyReaderSettings(SETTINGS, in);
  ReaderSettingsSnapshot out;
  captureReaderSettings(SETTINGS, out);
  std::printf("apply legacy built-in size: pt=%u lh=%u ws=%u mv=%u or=%u ix=%u pf=%u\n", out.readerFontPointSize,
              out.lineHeightPercent, out.wordSpacing, out.screenMarginVertical, out.orientation, out.indexingMethod,
              out.publisherFonts);
  std::strcpy(in.sdFontFamilyName, "Literata");
  applyReaderSettings(SETTINGS, in);
  captureReaderSettings(SETTINGS, out);
  std::printf("apply legacy SD size: pt=%u\n", out.readerFontPointSize);
  ReaderSettingsSnapshot a, b;
  b.ruledLines = 1;
  b.imageGrayscale = 0;
  std::strcpy(b.sdFontFamilyName, "X");
  std::printf("changed mask: %08x\n", changedReaderSettingsMask(b, a));
  applyReaderSettingsOverrides(a, b, changedReaderSettingsMask(b, a));
  std::printf("after overrides: rl=%u gr=%u sd=%s\n", a.ruledLines, a.imageGrayscale, a.sdFontFamilyName);
  std::printf("clamp auto page turn: %u %u %u\n", clampAutoPageTurnIntervalSeconds(0),
              clampAutoPageTurnIntervalSeconds(60), clampAutoPageTurnIntervalSeconds(999));
  return 0;
}
'''


def main():
    update = "--update" in sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="orbitink-reader-settings-") as directory:
        source_path = Path(directory) / "settings.cpp"
        binary = Path(directory) / "settings"
        source_path.write_text(fixtures() + CASES)
        subprocess.run(
            ["c++", "-std=c++20", "-Wall", "-I" + str(ROOT / "lib/Epub"), str(source_path), "-o", str(binary)],
            check=True,
        )
        output = subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout
    if update:
        EXPECTED.write_text(output)
        print(f"updated {EXPECTED.relative_to(ROOT)}")
        return
    expected = EXPECTED.read_text()
    if output != expected:
        import difflib

        sys.stdout.writelines(
            difflib.unified_diff(expected.splitlines(True), output.splitlines(True), "expected", "actual")
        )
        sys.exit("FAIL: reader_settings.bin behaviour changed")
    print("PASS: reader_settings.bin versions 1-17, damaged records, written bytes, render/Safe Mode records")


if __name__ == "__main__":
    main()
