#include <FileIndex.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <string>
#include <tuple>
#include <vector>

namespace {
bool acceptAll(const char*, bool) { return true; }

// Names whose order is known from how they are made: folders first, then the title without regard to case,
// the number by its value whatever its leading zeros, and the ending.
struct Item {
  std::string name;
  bool folder;
  std::tuple<bool, std::string, int, std::string> rank;
};

std::vector<Item> makeItems(const size_t count, const std::vector<std::string>& titles, const unsigned seed) {
  std::mt19937 random(seed);
  const std::vector<std::string> endings = {".epub", ".txt", " bis.epub"};
  std::vector<Item> items;
  for (size_t i = 0; items.size() < count; ++i) {
    const std::string& title = titles[random() % titles.size()];
    const int number = static_cast<int>(i * 7919 % 100003);  // distinct
    const std::string& ending = endings[random() % endings.size()];
    const bool folder = random() % 5 == 0;
    std::string written = title;
    if (random() % 2) std::transform(written.begin(), written.end(), written.begin(), ::toupper);
    written += std::string(random() % 3, '0') + std::to_string(number) + ending;
    items.push_back({written, folder, {!folder, title, number, ending}});
  }
  return items;
}

class FileIndexTest : public ::testing::Test {
 protected:
  void SetUp() override { fake::reset(); }

  static void place(const std::vector<Item>& items) {
    for (const auto& item : items) {
      fake::add("/Books/" + item.name);
      if (item.folder) fake::files["/Books/" + item.name]->directory = true;
    }
  }

  static void expectOrder(std::vector<Item> items) {
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.rank < b.rank; });
    FileIndex index;
    ASSERT_TRUE(index.open("/Books", acceptAll));
    ASSERT_EQ(index.totalCount(), items.size());
    FileIndex::Entry entry;
    for (size_t row = 0; row < items.size(); ++row) {
      ASSERT_TRUE(index.entryAt(row, entry));
      ASSERT_EQ(std::string(entry.name), items[row].name) << "row " << row;
      ASSERT_EQ(entry.isDir, items[row].folder);
    }
    EXPECT_FALSE(index.entryAt(items.size(), entry));
    for (size_t row = 0; row < items.size(); row += 37) EXPECT_EQ(index.findRowByName(items[row].name.c_str()), row);
    EXPECT_EQ(index.findRowByName("absent.epub"), SIZE_MAX);
  }
};

// The names of the last list all start with the same letters, beyond what a sort key holds.
const std::vector<std::string> TITLES[] = {{"tome ", "atlas ", "zola - "},
                                           {"an encyclopaedia in many volumes, volume "}};
}  // namespace

TEST_F(FileIndexTest, AFolderOfAnySizeIsListedInNaturalOrder) {
  for (const auto& titles : TITLES) {
    for (const size_t count : {0, 1, 63, 64, 65, 129, 1000}) {
      SCOPED_TRACE(testing::Message() << titles[0] << count);
      fake::reset();
      fake::add("/Books", "");
      fake::files["/Books"]->directory = true;
      const auto items = makeItems(count, titles, 7);
      place(items);
      expectOrder(items);
    }
  }
}

TEST_F(FileIndexTest, TheIndexIsReusedUntilTheFolderChanges) {
  auto items = makeItems(200, TITLES[0], 3);
  place(items);
  expectOrder(items);
  const auto written = fake::writesByPath;
  expectOrder(items);
  EXPECT_EQ(fake::writesByPath, written);

  fake::files.erase("/Books/" + items.back().name);
  items.pop_back();
  expectOrder(items);
  EXPECT_NE(fake::writesByPath, written);
}

TEST_F(FileIndexTest, AFailureLeavesNoWrongListAndTheNextOpeningRecovers) {
  const auto items = makeItems(200, TITLES[1], 5);
  for (int* failure : {&fake::failWrite, &fake::failRead, &fake::failRename}) {
    for (int at = 0;; at += failure == &fake::failRename ? 1 : 97) {
      fake::reset();
      place(items);
      *failure = at;
      {
        FileIndex index;
        if (index.open("/Books", acceptAll)) EXPECT_EQ(index.totalCount(), items.size());
      }
      const bool reached = fake::failureTriggered;
      *failure = -1;
      expectOrder(items);
      if (HasFatalFailure() || !reached) break;
    }
  }
}
