// Opening a book, compared with an independent reader (lxml, urllib) on the packages listed in
// make_package_cases.py. cases/packages.txt holds the book files and the expected answer.
#include <gtest/gtest.h>

#include <fstream>
#include <map>
#include <sstream>

#include "ContainerParser.h"
#include "ContentOpfParser.h"
#include "Epub/BookMetadataCache.h"
#include "TocNavParser.h"
#include "TocNcxParser.h"

namespace {

struct Case {
  std::map<std::string, std::string> files;
  std::string expected;
};

std::string fromHex(const std::string& hex) {
  std::string out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2)
    out.push_back(static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16)));
  return out;
}

// "=== case", then "--- file <path>" or "--- hex <path>" blocks, then "--- expect".
std::map<std::string, Case> readCases() {
  std::map<std::string, Case> cases;
  std::ifstream in(std::string(CONFORMANCE_CASES_DIR) + "/packages.txt");
  Case* current = nullptr;
  std::string* target = nullptr;
  std::string line;
  while (std::getline(in, line)) {
    if (line.rfind("=== ", 0) == 0) {
      current = &cases[line.substr(4)];
      target = nullptr;
    } else if (line.rfind("--- file ", 0) == 0) {
      target = &current->files[line.substr(9)];
    } else if (line.rfind("--- hex ", 0) == 0) {
      const std::string path = line.substr(8);
      std::getline(in, line);
      current->files[path] = fromHex(line);
      target = nullptr;
    } else if (line == "--- expect") {
      target = &current->expected;
    } else if (target) {
      *target += line + "\n";
    }
  }
  return cases;
}

template <typename Parser>
bool feed(Parser& parser, const std::string& text) {
  // The XML declaration comes in one piece, as from the archive; then every token is cut somewhere.
  size_t chunk = text.find("?>") == std::string::npos ? 7 : text.find("?>") + 2;
  for (size_t at = 0; at < text.size();) {
    const size_t size = std::min(chunk, text.size() - at);
    if (parser.write(reinterpret_cast<const uint8_t*>(text.data()) + at, size) != size) return false;
    at += size;
    chunk = 7;
  }
  return true;
}

std::string folderOf(const std::string& path) { return path.substr(0, path.find_last_of('/') + 1); }

// The steps of Epub::load(): container, package, nav document, then NCX when nav gave nothing.
std::string openBook(const Case& book) {
  const auto file = [&book](const std::string& path) {
    const auto it = book.files.find(path);
    return it == book.files.end() ? std::string() : it->second;
  };
  const std::string containerText = file("META-INF/container.xml");
  ContainerParser container(containerText.size());
  if (!container.setup() || !feed(container, containerText)) return "container unreadable\n";

  BookMetadataCache book_;
  const std::string cachePath = "/cache";
  const std::string base = folderOf(container.fullPath);
  const std::string packageText = file(container.fullPath);
  ContentOpfParser package(cachePath, base, packageText.size(), &book_);
  if (!package.setup() || !feed(package, packageText)) return "package unreadable\n";

  if (!package.tocNavPath.empty()) {
    const std::string navBase = folderOf(package.tocNavPath);
    const std::string navText = file(package.tocNavPath);
    TocNavParser nav(navBase, navText.size(), &book_);
    if (nav.setup()) feed(nav, navText);
  }
  if (book_.toc.empty() && !package.tocNcxPath.empty()) {
    const std::string ncxBase = folderOf(package.tocNcxPath);
    const std::string ncxText = file(package.tocNcxPath);
    TocNcxParser ncx(ncxBase, ncxText.size(), &book_);
    if (ncx.setup()) feed(ncx, ncxText);
  }

  std::ostringstream out;
  out << "package " << container.fullPath << "\ntitle " << package.title << "\nauthor " << package.author << "\ncover "
      << package.coverItemHref << "\n";
  for (const auto& href : book_.spine) out << "spine " << href << "\n";
  for (const auto& entry : book_.toc) {
    out << "toc " << entry.level << " | " << entry.title << " | " << entry.href << " | " << entry.anchor << "\n";
  }
  return out.str();
}

TEST(EpubPackageConformance, EveryCaseMatchesTheIndependentReader) {
  const auto cases = readCases();
  ASSERT_GE(cases.size(), 20u);
  for (const auto& [name, book] : cases) {
    SCOPED_TRACE(name);
    EXPECT_EQ(openBook(book), book.expected);
  }
}

}  // namespace
