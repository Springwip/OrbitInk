// Covers the sanitizer that turns BookOrbit's rendered devicePath (the account's
// KOReader file naming template, applied server-side) into a path this firmware is
// willing to create on the SD card.

#include <gtest/gtest.h>

#include <string>

#include "LibraryDepth.h"
#include "util/BookOrbitDevicePath.h"

namespace {

using BookOrbitDevicePath::sanitizeRelativePath;

std::string repeat(const char c, const size_t count) { return std::string(count, c); }

TEST(BookOrbitDevicePath, KeepsAFlatName) {
  EXPECT_EQ(sanitizeRelativePath("William Gibson - Neuromancer.epub"), "William Gibson - Neuromancer.epub");
}

TEST(BookOrbitDevicePath, KeepsTheTemplatesFolders) {
  EXPECT_EQ(sanitizeRelativePath("Sprawl/Sprawl - 01 - William Gibson - Neuromancer.epub"),
            "Sprawl/Sprawl - 01 - William Gibson - Neuromancer.epub");
}

TEST(BookOrbitDevicePath, DropsALeadingSlashSoThePathStaysRelative) {
  EXPECT_EQ(sanitizeRelativePath("/Series/Sprawl/Neuromancer.epub"), "Series/Sprawl/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, TreatsBackslashesAsSeparators) {
  EXPECT_EQ(sanitizeRelativePath("Series\\Sprawl\\Neuromancer.epub"), "Series/Sprawl/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, DropsTraversalSegments) {
  EXPECT_EQ(sanitizeRelativePath("../../Neuromancer.epub"), "Neuromancer.epub");
  EXPECT_EQ(sanitizeRelativePath("Series/../../../Neuromancer.epub"), "Series/Neuromancer.epub");
  EXPECT_EQ(sanitizeRelativePath("./Series/./Neuromancer.epub"), "Series/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, DropsEmptyAndBlankSegments) {
  EXPECT_EQ(sanitizeRelativePath("Series//   //Neuromancer.epub"), "Series/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, RejectsAPathWithNothingUsableLeft) {
  EXPECT_EQ(sanitizeRelativePath(""), "");
  EXPECT_EQ(sanitizeRelativePath("/"), "");
  EXPECT_EQ(sanitizeRelativePath("../.."), "");
  EXPECT_EQ(sanitizeRelativePath("   /  "), "");
}

TEST(BookOrbitDevicePath, AppendsTheExtensionWhenTheTemplateOmitsIt) {
  EXPECT_EQ(sanitizeRelativePath("Sprawl/Neuromancer"), "Sprawl/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, DoesNotDoubleAnExtensionItAlreadyHas) {
  EXPECT_EQ(sanitizeRelativePath("Neuromancer.EPUB"), "Neuromancer.EPUB");
}

TEST(BookOrbitDevicePath, ReplacesCharactersTheFilesystemRejects) {
  EXPECT_EQ(sanitizeRelativePath("Sci-Fi: Best of/Gibson? Neuromancer.epub"),
            "Sci-Fi_ Best of/Gibson_ Neuromancer.epub");
}

TEST(BookOrbitDevicePath, KeepsNonAsciiTitles) {
  EXPECT_EQ(sanitizeRelativePath("Séries/Léa Silhol - Avant l'Hiver.epub"), "Séries/Léa Silhol - Avant l'Hiver.epub");
}

TEST(BookOrbitDevicePath, KeepsEveryFolderAnUnusualTemplateAsksFor) {
  // Without a folder limit nesting is bounded by the path budget alone; downloads pass
  // the limit the Library's scan depth leaves (see the FolderLimit tests below).
  EXPECT_EQ(sanitizeRelativePath("a/b/c/d/e/Neuromancer.epub"), "a/b/c/d/e/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, ShedsFoldersUntilThePathFits) {
  const std::string deep = repeat('d', 100);
  const std::string wide = repeat('w', 100);
  // 100 + 1 + 100 + 1 + 16 is past the budget; the deepest folder goes first.
  EXPECT_EQ(sanitizeRelativePath(deep + "/" + wide + "/Neuromancer.epub"), deep + "/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, KeepsTheFileNameWhenEveryFolderHadToGo) {
  const std::string huge = repeat('x', 140);
  const std::string longName = repeat('n', 60) + ".epub";
  const std::string result = sanitizeRelativePath(huge + "/" + huge + "/" + longName);
  EXPECT_LE(result.size(), BookOrbitDevicePath::MAX_RELATIVE_PATH_BYTES);
  EXPECT_EQ(result, longName);
}

TEST(BookOrbitDevicePath, TruncatesAnOverlongSegmentInsteadOfDroppingIt) {
  const std::string result = sanitizeRelativePath(repeat('x', 400) + ".epub");
  EXPECT_LE(result.size(), BookOrbitDevicePath::MAX_RELATIVE_PATH_BYTES);
  EXPECT_NE(result.find(".epub"), std::string::npos);
}

TEST(BookOrbitDevicePath, CatalogFilenameFollowsTheServerPath) {
  EXPECT_EQ(BookOrbitDevicePath::catalogFilename("Sprawl/Neuromancer.epub", "Neuromancer", "William Gibson"),
            "/Sprawl/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, CatalogFilenameFallsBackToTitleAndAuthor) {
  EXPECT_EQ(BookOrbitDevicePath::catalogFilename("", "Neuromancer", "William Gibson"),
            "/Neuromancer - William Gibson.epub");
  EXPECT_EQ(BookOrbitDevicePath::catalogFilename("../..", "Neuromancer", ""), "/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, FolderLimitShedsTheDeepestFoldersFirst) {
  EXPECT_EQ(sanitizeRelativePath("a/b/c/d/e/Neuromancer.epub", 2), "a/b/Neuromancer.epub");
  EXPECT_EQ(sanitizeRelativePath("a/b/Neuromancer.epub", 2), "a/b/Neuromancer.epub");
  EXPECT_EQ(sanitizeRelativePath("a/b/Neuromancer.epub", 0), "Neuromancer.epub");
}

TEST(BookOrbitDevicePath, FolderLimitAndLengthBothApply) {
  const std::string wide = repeat('w', 100);
  // Two folders allowed, but the second would push the path past the budget.
  EXPECT_EQ(sanitizeRelativePath("a/" + wide + "/" + wide + "/Neuromancer.epub", 2), "a/" + wide + "/Neuromancer.epub");
}

TEST(BookOrbitDevicePath, FoldersAllowedBelowCountsTheDownloadFolderDepth) {
  using BookOrbitDevicePath::foldersAllowedBelow;
  const auto max = static_cast<size_t>(library::LIBRARY_MAX_DEPTH);
  EXPECT_EQ(foldersAllowedBelow(""), max);
  EXPECT_EQ(foldersAllowedBelow("/"), max);
  EXPECT_EQ(foldersAllowedBelow("/Books"), max - 1);
  EXPECT_EQ(foldersAllowedBelow("/Books/"), max - 1);
  EXPECT_EQ(foldersAllowedBelow("//Books//BookOrbit"), max - 2);
  EXPECT_EQ(foldersAllowedBelow("/a/b/c/d/e"), 0u);
  EXPECT_EQ(foldersAllowedBelow("/a/b/c/d/e/f"), 0u);
}

TEST(BookOrbitDevicePath, CatalogDestinationKeepsTheBookWithinTheLibrarysReach) {
  // "/Books" + 4 template folders reaches the Library's deepest level; a fifth is shed.
  const std::string destination =
      BookOrbitDevicePath::catalogDestination("/Books", "a/b/c/d/e/Neuromancer.epub", "Neuromancer", "William Gibson");
  EXPECT_EQ(destination, "/Books/a/b/c/d/Neuromancer.epub");
  size_t folders = 0;
  for (const char c : destination) folders += c == '/' ? 1 : 0;
  EXPECT_EQ(folders - 1, static_cast<size_t>(library::LIBRARY_MAX_DEPTH));
  EXPECT_EQ(BookOrbitDevicePath::catalogDestination("/Books", "Sprawl/Neuromancer.epub", "Neuromancer", ""),
            "/Books/Sprawl/Neuromancer.epub");
  EXPECT_EQ(BookOrbitDevicePath::catalogDestination("/Books", "", "Neuromancer", "William Gibson"),
            "/Books/Neuromancer - William Gibson.epub");
}

}  // namespace
