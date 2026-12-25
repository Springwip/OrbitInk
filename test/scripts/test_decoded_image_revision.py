#!/usr/bin/env python3
"""Check that upgrade artwork paths bypass old pixels and agree across callers."""

from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def function(path, signature):
    source = (ROOT / path).read_text()
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


EPUB_SOURCE = (ROOT / "lib/Epub/Epub.cpp").read_text()
# The thumbnail revision constants sit beside the path builders, outside any function.
parts = [line for line in EPUB_SOURCE.splitlines() if line.startswith("constexpr ") and "ThumbRevision" in line]
assert len(parts) == 2, parts
parts += [function("lib/Epub/Epub.cpp", signature) for signature in (
    "void normalizeThumbDimensions(",
    "void removeSupersededThumb(",
    "void removeSupersededCovers(",
    "std::string getThumbBmpPathForDimensions(",
    "std::string getAdaptiveThumbBmpPathForDimensions(",
    "std::string Epub::getCoverBmpPath(",
    "std::string Epub::getThumbBmpPath() const",
    "std::string Epub::getThumbBmpPath(int width, int height) const",
    "std::string Epub::getAdaptiveThumbBmpPath(",
)]
IMAGE_BLOCK_SOURCE = (ROOT / "lib/Epub/Epub/blocks/ImageBlock.cpp").read_text()
parts += [line for line in IMAGE_BLOCK_SOURCE.splitlines() if line.startswith("constexpr int ") and "_PXC_REVISION =" in line]
parts += [function("lib/Epub/Epub/blocks/ImageBlock.cpp", signature) for signature in (
    "std::string cacheStem(",
    "std::string grayCachePath(",
    "std::string monoCachePath(",
    "std::string getCachePath(",
)]
parts += [function("src/RecentBooksStore.cpp", "void refreshEpubCoverPath(")]
parts += [function("src/components/UITheme.cpp", "std::string UITheme::getCoverThumbPath(const std::string& coverBmpPath, int width")]

with tempfile.TemporaryDirectory(prefix="crossink-image-revision-") as directory:
    directory = Path(directory)
    (directory / "production.inc").write_text("#include \"" + str(ROOT / "lib/StoragePaths/StoragePaths.h") + "\"\n#define ORBITINK_COVER_BITS 1\n" + "\n".join(parts))
    (directory / "test.cpp").write_text(r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include "lib/GfxRenderer/ImageToneProfile.h"
constexpr int kDefaultThumbHeight = 180;
constexpr char kWidthPlaceholder[] = "[WIDTH]";
constexpr char kHeightPlaceholder[] = "[HEIGHT]";
constexpr size_t kWidthPlaceholderLength = sizeof(kWidthPlaceholder) - 1;
constexpr size_t kHeightPlaceholderLength = sizeof(kHeightPlaceholder) - 1;
struct Epub {
  std::string cachePath = "/cache";
  Epub(const std::string&, const char*) {}
  std::string getCoverBmpPath(bool, ImageToneProfile) const;
  std::string getThumbBmpPath() const;
  std::string getThumbBmpPath(int, int) const;
  std::string getAdaptiveThumbBmpPath(int, int) const;
};
struct RecentBook {
  std::string path, title, author, coverBmpPath;
};
namespace FsHelpers {
bool hasEpubExtension(const std::string& path) { return path.ends_with(".epub"); }
}
struct {
  std::set<std::string> files;
  bool exists(const char* path) const { return files.contains(path); }
  bool remove(const char* path) { return files.erase(path) == 1; }
} Storage;
#define LOG_ERR(...) ((void)0)
struct UITheme {
  static std::string getCoverThumbPath(const std::string&, int, int, bool);
};
#include "production.inc"
int main() {
  Epub epub("/book.epub", "/.crosspoint");
  // Upgrade with old covers and both historical thumbnail names still on SD.
  Storage.files = {"/cache/cover.bmp", "/cache/cover_crop_picco_image.bmp",
                   "/cache/thumb_120x180.bmp", "/cache/thumb_180.bmp",
                   "/cache/thumb_120x180_fit.bmp", "/cache/img_0_1.pxc",
                   "/cache/img_0_1_v2.pxc", "/cache/img_0_2_png_v3.pxc"};
  for (bool crop : {false, true}) {
    for (auto tone : {ImageToneProfile::Legacy, ImageToneProfile::Even}) {
      assert(!Storage.exists(epub.getCoverBmpPath(crop, tone).c_str()));
    }
  }
  const auto thumbnail = epub.getThumbBmpPath(120, 180);
  assert(!Storage.exists(thumbnail.c_str()));
  assert(UITheme::getCoverThumbPath(epub.getThumbBmpPath(), 120, 180, true) == thumbnail);
  assert(!Storage.exists(epub.getAdaptiveThumbBmpPath(120, 180).c_str()));
  for (const std::string path : {"/cache/img_0_1.jpg", "/cache/img_0_2.png"}) {
    const auto gray = getCachePath(path, true);
    const auto mono = getCachePath(path, false);
    assert(gray != mono && !Storage.exists(gray.c_str()) && !Storage.exists(mono.c_str()));
  }
  RecentBook book{"/book.epub", "Saved title", "Saved author", "/cache/thumb_[WIDTH]x[HEIGHT].bmp"};
  refreshEpubCoverPath(book);
  assert(book.path == "/book.epub" && book.title == "Saved title" && book.author == "Saved author");
  assert(book.coverBmpPath == epub.getThumbBmpPath());
  // A concrete old saved path is refreshed too; other formats keep their path.
  book.coverBmpPath = "/cache/thumb_120x180.bmp";
  refreshEpubCoverPath(book);
  assert(book.coverBmpPath == epub.getThumbBmpPath());
  const auto current = book.coverBmpPath;
  refreshEpubCoverPath(book);
  assert(book.coverBmpPath == current);
  book.path = "/book.xtc";
  book.coverBmpPath = "/cache/xtc.bmp";
  refreshEpubCoverPath(book);
  assert(book.coverBmpPath == "/cache/xtc.bmp");
  // Once regenerated, all consumers resolve the same new file.
  Storage.files.insert(thumbnail);
  book.coverBmpPath = current;
  assert(Storage.exists(UITheme::getCoverThumbPath(book.coverBmpPath, 120, 180, true).c_str()));

  // Thumbnails revision 5 (after 2.1.0-beta.7, PNG covers cropped in height): an older
  // file of the same size is never drawn, and goes once its successor is written; nothing
  // else does.
  Storage.files = {"/cache/thumb_120x180_v4.bmp", "/cache/thumb_120x180_v3.bmp", "/cache/thumb_120x180_v2.bmp", "/cache/thumb_120x180_fit_v3.bmp",
                   "/cache/thumb_47x66_v3.bmp", "/cache/cover_v2.bmp"};
  assert(epub.getThumbBmpPath(120, 180) == "/cache/thumb_120x180_v5.bmp");
  assert(epub.getAdaptiveThumbBmpPath(120, 180) == "/cache/thumb_120x180_fit_v5.bmp");
  assert(epub.getThumbBmpPath().ends_with("_v5.bmp"));
  assert(!Storage.exists(UITheme::getCoverThumbPath(epub.getThumbBmpPath(), 120, 180, true).c_str()));
  removeSupersededThumb(epub.getThumbBmpPath(120, 180));
  assert(!Storage.exists("/cache/thumb_120x180_v4.bmp"));
  assert(!Storage.exists("/cache/thumb_120x180_v3.bmp") && !Storage.exists("/cache/thumb_120x180_v2.bmp"));
  assert(Storage.exists("/cache/thumb_120x180_fit_v3.bmp"));
  removeSupersededThumb(epub.getAdaptiveThumbBmpPath(120, 180));
  assert(!Storage.exists("/cache/thumb_120x180_fit_v3.bmp"));
  // Only a revision 5 name is ever rewritten to its predecessors.
  removeSupersededThumb("/cache/cover_v2.bmp");
  removeSupersededThumb("/cache/thumb_47x66_v5.bmp.tmp");
  assert(Storage.exists("/cache/cover_v2.bmp") && Storage.exists("/cache/thumb_47x66_v3.bmp"));

  // Full-screen covers: the cropped one has a new revision, the whole one keeps its file.
  assert(epub.getCoverBmpPath(false, ImageToneProfile::Even) == "/cache/cover_absolute_v2.bmp");
  assert(epub.getCoverBmpPath(true, ImageToneProfile::Even) == "/cache/cover_crop_absolute_v3.bmp");
  snprintf(g_panelGrayLevelsTag, sizeof(g_panelGrayLevelsTag), "_lv0057a8ff");
  const std::set<std::string> kept = {"/cache/cover_v2.bmp", "/cache/cover_crop_v2.bmp",
                                      "/cache/cover_absolute_lv0057a8ff_v2.bmp",
                                      "/cache/cover_crop_absolute_lv0057a8ff_v3.bmp"};
  Storage.files = kept;
  Storage.files.insert({"/cache/cover_absolute_v2.bmp", "/cache/cover_crop_absolute_v2.bmp",
                        "/cache/cover_crop_absolute_v3.bmp", "/cache/cover_crop_absolute_lv0057a8ff_v2.bmp"});
  for (const bool crop : {false, true}) {
    removeSupersededCovers("/cache", crop, ImageToneProfile::Even, epub.getCoverBmpPath(crop, ImageToneProfile::Even));
  }
  assert(Storage.files == kept);
  removeSupersededCovers("/cache", true, ImageToneProfile::Legacy, epub.getCoverBmpPath(true, ImageToneProfile::Legacy));
  assert(!Storage.exists("/cache/cover_crop_v2.bmp") && Storage.exists("/cache/cover_v2.bmp"));
}
''')
    executable = directory / "test"
    subprocess.run(["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", "-I" + str(ROOT),
                    str(directory / "test.cpp"), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
print("PASS: stale artwork bypass, thumbnail producer/consumer agreement, recent-book upgrade, revision 5 cleanup")
