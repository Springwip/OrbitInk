#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "network/BookOrbitCatalogClient.h"

/** One row of the BookOrbit catalog's listings. */
struct BookOrbitCatalogEntry {
  enum class Type { SECTION, FACET_SECTION, FACET, LOCAL_SECTION, LOCAL_BOOK, SEARCH, BOOK };

  Type type;
  std::string title;
  // Author, for BOOK/LOCAL_BOOK entries; the entry count for the root's sections, which the
  // list shows in the row's value slot (rootCount()).
  std::string subtitle;
  // Section id (SECTION/FACET_SECTION/LOCAL_SECTION), facet entry id (FACET), or for a
  // BOOK the list section its listing's sort files it under (its series, the day it was
  // added), empty when that sort has none.
  std::string sectionId;
  std::string seriesId;  // numeric series id, for FACET entries of the series facet
  std::string path;      // SD path: LOCAL_BOOK entries, and BOOK entries already on the device
  int64_t bookId = 0;
  bool onDevice = false;  // BOOK entries: a matching file already exists on the device (at `path`)
  uint16_t page = 0;      // listing page the row came from; 0 for the root and In progress
  // Length of `title` before its " (count)" badge, 0 when it has none. A listing opened
  // from the row is titled without it: its header counts what the listing holds.
  uint16_t badgeAt = 0;
  // BOOK entries: the server's cover (see BookOrbitCatalogBook), and whether the cover grid
  // already has it on the card (CoverReady), knows there is none to have (CoverNone), or has
  // not asked yet (CoverUnknown).
  enum CoverState : uint8_t { CoverUnknown, CoverReady, CoverNone };
  uint32_t coverVersion = 0;
  bool hasCover = false;
  bool coverKnown = false;
  uint8_t coverState = CoverUnknown;
};

/**
 * What each catalog listing's rows hold, made from what the server or the SD card
 * returned: the root's sections with their counts, a facet listing's entries, a server
 * book list's books with their on-device mark, and the two on-device lists. The browser
 * decides where the rows go (see BookOrbitCatalogWindow); these say what is in them.
 */
namespace BookOrbitCatalogRows {

// Root sections that list facets (authors, series...) rather than books.
bool isFacetSection(const std::string& sectionId);

// A root section row (not a facet entry, a book or Search).
bool isRootRow(const BookOrbitCatalogEntry& entry);

// The count a root section row shows right-aligned, or nullptr when it has none.
const char* rootCount(const BookOrbitCatalogEntry& entry);

// The heading of the root group a row belongs to (Books, Browse, On this device), or
// nullptr for Search and for rows outside the root.
const char* rootGroupHeading(const BookOrbitCatalogEntry& entry);

// A row's title without the count badge the root and facet listings give it.
std::string titleWithoutBadge(const BookOrbitCatalogEntry& entry);

// Rows the root holds beyond the server's sections: Search, Want to read and the two
// on-device lists.
constexpr size_t ROOT_EXTRA_ROWS = 4;

// The root, in three groups under Search: the book sections (the server's, then the
// want-to-read shelf when the server has one), the facet sections (authors, series,
// collections, smart scopes, libraries), and the On device and In progress lists. Each
// section carries the count the server gave (an older server without the dashboard gives
// none) for the row's value slot.
void appendRoot(std::vector<BookOrbitCatalogEntry>& rows, const std::vector<BookOrbitCatalogSection>& sections,
                const BookOrbitCatalogCounts& counts, int onDeviceCount, size_t inProgressCount);

// The books In progress lists: those with local reading progress, the recent-books list
// minus finished ones. Appends their rows when a sink is given, and returns the count either
// way, so the root can badge the category without building its rows.
size_t collectInProgress(std::vector<BookOrbitCatalogEntry>* sink);

// In progress in title order, then author.
void sortByTitle(std::vector<BookOrbitCatalogEntry>& rows);

// The rows of a facet page, a server book page and an On device page, each filled in
// place (see BookOrbitCatalogWindow::placePage) and taking the strings it is given. A book
// row's devicePath is where the book is on the card, empty when it is not (see
// BookOrbitCatalogDownload::findOnDevice(), which answers for a whole page).
void setFacet(BookOrbitCatalogEntry& entry, BookOrbitFacetEntry&& facet);
void setBook(BookOrbitCatalogEntry& entry, BookOrbitCatalogBook&& book, std::string&& devicePath);
void setLocalBook(BookOrbitCatalogEntry& entry, std::string&& path);

// The book listing a facet row opens; facetSectionId is the facet listing's own section.
BookOrbitBookQuery facetBookQuery(const std::string& facetSectionId, const BookOrbitCatalogEntry& facet);

}  // namespace BookOrbitCatalogRows
