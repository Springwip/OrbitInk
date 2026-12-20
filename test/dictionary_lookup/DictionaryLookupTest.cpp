#include <Arduino.h>
#include <Dictionary.h>
#include <Utf8.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>

namespace {
using namespace dictionary_test;
void be32(std::string& data, uint32_t value) {
  for (int shift = 24; shift >= 0; shift -= 8) data.push_back(static_cast<char>(value >> shift));
}
void le32(std::string& data, uint32_t value) {
  for (int shift = 0; shift <= 24; shift += 8) data.push_back(static_cast<char>(value >> shift));
}
class DictionaryLookup : public ::testing::Test {
 protected:
  void SetUp() override {
    files.clear();
    readers.clear();
    bytesRead.clear();
    // Every card fault of the shared stub, not only reads: DictZipTest cases set the
    // others, and a case must not inherit them from whatever ran before it.
    failRead = failWrite = failSync = false;
    duplicateOpens = 0;
    Dictionary::setLookupDictPathOverride("/test");
  }
  void TearDown() override {
    Dictionary::clearLookupDictPathOverride();
    EXPECT_EQ(duplicateOpens, 0u);
    for (const auto& reader : readers) EXPECT_EQ(reader.second, 0) << reader.first;
  }
  void index(std::vector<std::string> words, const std::string& accelerator = "") {
    std::sort(words.begin(), words.end());
    std::string idx, oft(38, '\0'), cspt("CSPT\1\20\20\0", 8);
    le32(cspt, static_cast<uint32_t>((words.size() + 15) / 16));
    for (size_t i = 0; i < words.size(); ++i) {
      if (i && i % 32 == 0) le32(oft, static_cast<uint32_t>(idx.size()));
      if (i % 16 == 0) {
        std::string prefix = words[i].substr(0, 16);
        prefix.resize(16, '\0');
        cspt += prefix;
        le32(cspt, static_cast<uint32_t>(idx.size()));
      }
      idx += words[i];
      idx.push_back('\0');
      be32(idx, static_cast<uint32_t>(i));
      be32(idx, 1);
    }
    files["/test.idx"] = idx;
    files["/test.dict"] = std::string(words.size(), 'x');
    if (accelerator == "oft") files["/test.idx.oft"] = oft;
    if (accelerator == "cspt") files["/test.idx.oft.cspt"] = cspt;
    if (accelerator == "qidx") ASSERT_TRUE(Dictionary::prepareQuickIndex());
  }
  DictLocation lookup(const std::string& word) { return Dictionary::locate(Dictionary::cleanWord(word)); }
};
TEST_F(DictionaryLookup, ExactPointedWinsAndUnpointedDoesNotChooseAmbiguousPointedEntry) {
  index({"שָׁלוֹם", "שלום", "שֶׁלוֹם"});
  EXPECT_EQ(lookup("שָׁלוֹם").headword, "שָׁלוֹם");
  EXPECT_EQ(lookup("שלום").headword, "שלום");
  EXPECT_EQ(lookup("שֻׁלוֹם").headword, "שלום");
  index({"שָׁלוֹם", "שֶׁלוֹם"});
  EXPECT_FALSE(lookup("שלום").found);
  EXPECT_FALSE(lookup("שֻׁלוֹם").found);
}
TEST_F(DictionaryLookup, FallbackStripsMarksBeforeRetrimmingEdges) {
  index({"שלום", "בראשית ברא"});
  EXPECT_EQ(Dictionary::cleanWord("שָׁלוֹם"), "שָׁלוֹם");
  for (const char* query : {"שָׁלוֹם", "\u0591“שָׁלוֹם!”\u05B0", "\u05B0「שָׁלוֹם」\u0591"})
    EXPECT_EQ(lookup(query).headword, "שלום");
  EXPECT_EQ(lookup("בְּרֵאשִׁ֖ית בָּרָ֣א").headword, "בראשית ברא");
  EXPECT_FALSE(lookup("\u0591 !\u05B0").found);
  EXPECT_FALSE(lookup("").found);
}
TEST_F(DictionaryLookup, ArabicKeepsShaddahHamzaMaddahAndOtherMarks) {
  index({"شكل", "شكّل", "أ", "إ", "آ", "ا\u0654", "ا\u0655", "ا\u0653", "ش\u0656كل"});
  EXPECT_EQ(lookup("شَكَّلَ").headword, "شكّل");
  EXPECT_EQ(lookup("شَكَلَ").headword, "شكل");
  EXPECT_EQ(lookup("شَكَّٰلَ").headword, "شكّل");
  for (const char* key : {"أ", "إ", "آ", "ا\u0654", "ا\u0655", "ا\u0653", "ش\u0656كل"})
    EXPECT_EQ(lookup(std::string(key) + "\u064E").headword, key);
  index({"شكل", "ا"});
  for (const char* query : {"شَكَّلَ", "أَ", "ا\u0654َ", "ا\u0655َ", "ا\u0653َ", "ش\u0656كلَ"})
    EXPECT_FALSE(lookup(query).found) << query;
}
TEST_F(DictionaryLookup, AllSpecifiedMarksAndAdjacentCodepoints) {
  index({"אב", "شك"});
  for (uint32_t cp = 0x0590; cp <= 0x05CA; ++cp) {
    const bool removed = (cp >= 0x0591 && cp <= 0x05BD) || cp == 0x05BF || cp == 0x05C1 || cp == 0x05C2 ||
                         cp == 0x05C4 || cp == 0x05C5 || (cp >= 0x05C7 && cp <= 0x05C9);
    char mark[5] = {};
    utf8AppendCodepoint(mark, cp);
    EXPECT_EQ(lookup(std::string("א") + mark + "ב").found, removed) << cp;
  }
  EXPECT_TRUE(lookup("א\uFB1Eב").found);
  for (uint32_t cp = 0x064A; cp <= 0x0671; ++cp) {
    char mark[5] = {};
    utf8AppendCodepoint(mark, cp);
    EXPECT_EQ(lookup(std::string("ش") + mark + "ك").found,
              (cp >= 0x064B && cp <= 0x0650) || cp == 0x0652 || cp == 0x0670)
        << cp;
  }
}
TEST_F(DictionaryLookup, PreservesNfcCasePreferenceAndStemming) {
  index({"CAFÉ", "café", "run", "שלום"});
  EXPECT_EQ(lookup("“cafe\u0301!”").headword, "café");
  bool stem = true;
  EXPECT_EQ(Dictionary::locateWithStemVariants("שָׁלוֹם", &stem).headword, "שלום");
  EXPECT_FALSE(stem);
  EXPECT_EQ(Dictionary::locateWithStemVariants("running", &stem).headword, "run");
  EXPECT_TRUE(stem);
}
TEST_F(DictionaryLookup, FrenchDictionaryResolvesConjugationsAndAgreements) {
  // Matcha Reader's French rules (MIT): the .ifo language selects them.
  index({"parler", "journal", "heureux", "éteindre", "élever", "eau", "lent"});
  files["/test.ifo"] = "StarDict's dict ifo file\nversion=3.0.0\nlang=fr-fr\n";
  bool stem = false;
  for (const auto& [surface, lemma] : std::vector<std::pair<const char*, const char*>>{{"parlaient", "parler"},
                                                                                       {"journaux", "journal"},
                                                                                       {"heureuse", "heureux"},
                                                                                       {"éteignit", "éteindre"},
                                                                                       {"Élevait", "élever"},
                                                                                       {"l’eau", "eau"},
                                                                                       {"lentement", "lent"}}) {
    const DictLocation found = Dictionary::locateWithStemVariants(Dictionary::cleanWord(surface), &stem);
    EXPECT_EQ(found.headword, lemma) << surface;
    EXPECT_TRUE(stem) << surface;
  }
}
TEST_F(DictionaryLookup, UntaggedDictionaryKeepsTheEnglishRules) {
  index({"parler", "run"});
  bool stem = false;
  EXPECT_FALSE(Dictionary::locateWithStemVariants("parlaient", &stem).found);
  EXPECT_EQ(Dictionary::locateWithStemVariants("running", &stem).headword, "run");
  EXPECT_TRUE(stem);
}
TEST_F(DictionaryLookup, CapitalizedNonAsciiWordsRetryInLowercase) {
  // Adapted from CrossPoint Reader PR #4724: a sentence-initial capital outside A-Z.
  index({"été", "être", "école", "ωμέγα", "привет", "Ève"});
  EXPECT_EQ(lookup("Été").headword, "été");
  EXPECT_EQ(lookup("ÉCOLE").headword, "école");
  EXPECT_EQ(lookup("Être,").headword, "être");
  EXPECT_EQ(lookup("Ωμέγα").headword, "ωμέγα");
  EXPECT_EQ(lookup("Привет").headword, "привет");
  // An exact capitalized headword still wins over the lowercase retry.
  EXPECT_EQ(lookup("Ève").headword, "Ève");
  EXPECT_FALSE(lookup("Étoile").found);
  std::string syn = "été";
  syn.push_back('\0');
  be32(syn, 1);
  files["/test.syn"] = syn;
  EXPECT_EQ(Dictionary::resolveAltForm("Été").headword, "école");
}
TEST_F(DictionaryLookup, LongScansSleepSoTheIdleTaskRuns) {
  // A first lookup in a large dictionary builds its .qidx in one scan of the .idx. On an
  // EEGO A4 that scan never slept and the 5 s task watchdog aborted the lookup worker.
  std::vector<std::string> words;
  words.reserve(6000);
  char word[16];
  for (int i = 0; i < 6000; ++i) {
    snprintf(word, sizeof(word), "mot%05d", i);
    words.emplace_back(word);
  }
  index(words);
  ASSERT_GT(files["/test.idx"].size(), 64u * 1024u);
  delayCalls = 0;
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_GE(delayCalls, files["/test.idx"].size() / (32u * 1024u));
  // An unprepared dictionary is scanned linearly from its first entry.
  files.erase("/test.qidx");
  delayCalls = 0;
  EXPECT_EQ(lookup("mot05999").headword, "mot05999");
  EXPECT_GE(delayCalls, 6000u / 512u);
}
TEST_F(DictionaryLookup, FirstLookupInUnpreparedDictionaryBuildsItsIndexOnce) {
  // The French dictionary had neither .idx.oft.cspt nor .qidx: the first lookup builds .qidx.
  std::vector<std::string> words;
  for (int i = 0; i < 2000; ++i) words.push_back("mot" + std::to_string(10000 + i));
  index(words);
  ASSERT_FALSE(files.count("/test.qidx"));
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  ASSERT_TRUE(files.count("/test.qidx"));
  EXPECT_FALSE(files.count("/test.qidx.tmp"));
  const std::string built = files["/test.qidx"];
  // Successive lookups reuse it, found or not.
  for (int round = 0; round < 3; ++round) {
    ASSERT_TRUE(Dictionary::prepareQuickIndex());
    EXPECT_EQ(lookup("mot11999").headword, "mot11999");
    EXPECT_EQ(lookup("Mot10000").headword, "mot10000");
    EXPECT_FALSE(lookup("motinexistant").found);
    EXPECT_FALSE(lookup("Étoile").found);
  }
  EXPECT_EQ(files["/test.qidx"], built);
}
TEST_F(DictionaryLookup, CorruptOrTruncatedQuickIndexIsRebuilt) {
  std::vector<std::string> words;
  for (int i = 0; i < 1000; ++i) words.push_back("mot" + std::to_string(10000 + i));
  index(words);
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  const std::string good = files["/test.qidx"];
  for (const std::string& bad :
       {std::string(), good.substr(0, 12), good.substr(0, good.size() - 4), std::string(good.size(), '\xff')}) {
    files["/test.qidx"] = bad;
    ASSERT_TRUE(Dictionary::prepareQuickIndex());
    EXPECT_EQ(files["/test.qidx"], good);
    EXPECT_EQ(lookup("mot10999").headword, "mot10999");
  }
  // A leftover .tmp from a build cut short (watchdog, power loss) is overwritten.
  files.erase("/test.qidx");
  files["/test.qidx.tmp"] = "partial";
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_EQ(files["/test.qidx"], good);
  EXPECT_FALSE(files.count("/test.qidx.tmp"));
}
TEST_F(DictionaryLookup, CancelledIndexBuildLeavesNoIndexAndRetries) {
  std::vector<std::string> words;
  for (int i = 0; i < 3000; ++i) words.push_back("mot" + std::to_string(10000 + i));
  index(words);
  int polls = 0;
  DictLookupCallbacks cbs;
  cbs.ctx = &polls;
  cbs.shouldCancel = [](void* ctx) { return ++*static_cast<int*>(ctx) > 3; };
  EXPECT_FALSE(Dictionary::prepareQuickIndex(cbs));
  EXPECT_FALSE(files.count("/test.qidx"));
  EXPECT_FALSE(files.count("/test.qidx.tmp"));
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_EQ(lookup("mot12999").headword, "mot12999");
}
TEST_F(DictionaryLookup, AcceleratorBoundariesPreserveOriginalIndexOrdering) {
  for (const std::string accelerator : {"", "oft", "cspt", "qidx"}) {
    for (const size_t boundary : {16u, 32u, 256u, 512u}) {
      files.clear();
      std::vector<std::string> words;
      // Pointed entries sort BEFORE their stripped spelling. Folding the index
      // during comparisons would make the key sequence non-monotonic.
      for (size_t i = 0; i < boundary; ++i) {
        char suffix[16];
        std::snprintf(suffix, sizeof(suffix), "%04zu", i);
        words.push_back(std::string("שָ") + suffix);
      }
      words.push_back("שלום");
      words.push_back("ת");
      index(words, accelerator);
      EXPECT_EQ(lookup("שָׁלוֹם").headword, "שלום") << accelerator << boundary;
      EXPECT_EQ(lookup(words.front()).headword, words.front()) << accelerator << boundary;
      EXPECT_EQ(lookup("ת").headword, "ת") << accelerator << boundary;
      EXPECT_FALSE(lookup("תָא").found);
    }
  }
}
TEST_F(DictionaryLookup, SynonymsPreferExactThenRetryStripped) {
  index({"exact", "fallback"});
  std::string syn = "שָׁלוֹם";
  syn.push_back('\0');
  be32(syn, 0);
  syn += "שלום";
  syn.push_back('\0');
  be32(syn, 1);
  files["/test.syn"] = syn;
  EXPECT_EQ(Dictionary::resolveAltForm("שָׁלוֹם").headword, "exact");
  EXPECT_EQ(Dictionary::resolveAltForm("שֻׁלוֹם").headword, "fallback");
}
TEST_F(DictionaryLookup, PreparedPrefixTiesFindEveryHeadwordAndSynonym) {
  // Sixteen bytes includes only the first byte of the accented character.
  const std::string prefix = "abcdefghijklmnoé";
  std::vector<std::string> words;
  std::string syn, synCspt("CSPT\1\20\20\0", 8);
  le32(synCspt, 4);
  for (unsigned i = 0; i < 64; ++i) {
    char suffix[4];
    std::snprintf(suffix, sizeof(suffix), "%02u", i);
    words.push_back(prefix + suffix);
    if (i % 16 == 0) {
      synCspt += words.back().substr(0, 16);
      le32(synCspt, syn.size());
    }
    syn += words.back();
    syn.push_back('\0');
    be32(syn, 63 - i);
  }
  index(words, "cspt");
  files["/test.syn"] = syn;
  files["/test.syn.oft.cspt"] = synCspt;
  for (unsigned i = 0; i < words.size(); ++i) {
    auto direct = lookup(words[i]);
    ASSERT_TRUE(direct.found) << i;
    EXPECT_EQ(direct.offset, i);
    auto alias = Dictionary::resolveAltForm(words[i]);
    ASSERT_TRUE(alias.found) << i;
    EXPECT_EQ(alias.offset, 63 - i);
  }
}

TEST_F(DictionaryLookup, AutomaticallyIndexesAliasesAndUsesTheirExactNumberedDefinition) {
  std::vector<std::string> words(600, "same");
  index(words);
  std::string syn;
  for (unsigned i = 0; i < words.size(); ++i) {
    char word[16];
    std::snprintf(word, sizeof(word), "alias%03u", i);
    syn += word;
    syn.push_back('\0');
    be32(syn, i);
  }
  files["/test.syn"] = syn;
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  ASSERT_EQ(files.at("/test.syn.qidx").size(), 20 + 3 * 4);
  const auto savedIdx = files.at("/test.qidx");
  for (unsigned i : {0u, 255u, 256u, 511u, 512u, 599u}) {
    char word[16];
    std::snprintf(word, sizeof(word), "alias%03u", i);
    bytesRead.clear();
    auto result = Dictionary::resolveAltForm(word);
    ASSERT_TRUE(result.found);
    EXPECT_EQ(result.headword, "same");
    EXPECT_EQ(result.folderPath, "/test");
    EXPECT_EQ(result.offset, i);
    EXPECT_EQ(result.size, 1u);
    // A numbered jump reads at most one 256-entry block. Synonym bisection also probes sample words.
    EXPECT_LE(bytesRead["/test.idx"], 256u * 13);
    EXPECT_LE(bytesRead["/test.syn"], 260u * 13);
  }
  files["/test.syn"] += std::string("bad\0", 4);
  be32(files["/test.syn"], 600);
  const auto oldSynIndex = files.at("/test.syn.qidx");
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_NE(files.at("/test.syn.qidx"), oldSynIndex);
  EXPECT_EQ(files.at("/test.qidx"), savedIdx);
  EXPECT_FALSE(Dictionary::resolveAltForm("bad").found);
}

TEST_F(DictionaryLookup, PreparedHeadwordOffsetsDoNotSuppressSynonymIndexing) {
  index(std::vector<std::string>(64, "same"), "oft");
  files["/test.syn"] = std::string("alias\0", 6);
  be32(files["/test.syn"], 63);
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_TRUE(files.count("/test.syn.qidx"));
  EXPECT_FALSE(files.count("/test.qidx"));
  const auto result = Dictionary::resolveAltForm("alias");
  ASSERT_TRUE(result.found);
  EXPECT_EQ(result.offset, 63u);
}

TEST_F(DictionaryLookup, NumberedDefinitionsUse64BitIndexRecordWidth) {
  files["/test.ifo"] = "StarDict's dict ifo file\nidxoffsetbits=64\n";
  for (uint32_t i = 0; i < 258; ++i) {
    auto& idx = files["/test.idx"];
    idx += std::string("same\0", 5);
    be32(idx, i == 257 ? 1 : 0);
    be32(idx, i);
    be32(idx, 3);
  }
  files["/test.syn"] = std::string("alias\0", 6);
  be32(files["/test.syn"], 256);
  files["/test.syn"] += std::string("huge\0", 5);
  be32(files["/test.syn"], 257);
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  auto result = Dictionary::resolveAltForm("alias");
  ASSERT_TRUE(result.found);
  EXPECT_EQ(result.offset, 256u);
  EXPECT_EQ(result.size, 3u);
  EXPECT_FALSE(Dictionary::resolveAltForm("huge").found);
}

TEST_F(DictionaryLookup, IncompleteSynonymBuildLeavesHeadwordsUsableAndCanRetry) {
  index({"word"}, "qidx");
  files["/test.syn"] = "alias";
  EXPECT_FALSE(Dictionary::prepareQuickIndex());
  EXPECT_FALSE(files.count("/test.syn.qidx"));
  EXPECT_FALSE(files.count("/test.syn.qidx.tmp"));
  EXPECT_TRUE(lookup("word").found);
  files["/test.syn"].push_back('\0');
  be32(files["/test.syn"], 0);
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_EQ(Dictionary::resolveAltForm("alias").headword, "word");
}

TEST_F(DictionaryLookup, ReadErrorsAndCancellationDoNotBecomeFallbackHits) {
  index({"שלום"});
  failRead = true;
  const auto failed = lookup("שָׁלוֹם");
  EXPECT_TRUE(failed.readError);
  EXPECT_FALSE(failed.found);
  failRead = false;
  DictLookupCallbacks callbacks;
  callbacks.shouldCancel = [](void*) { return true; };
  EXPECT_FALSE(Dictionary::locate("שָׁלוֹם", callbacks).found);
}
}  // namespace

// OrbitInk Next lot 4: indexing a dictionary when it is chosen or installed, with progress
// and a way to stop, before its first lookup.
namespace {
struct IndexEvents {
  std::vector<std::pair<uint32_t, uint32_t>> progress;
  uint32_t stopAfter = 0;  // stop once this many bytes are scanned; 0 never stops
};
void recordIndexProgress(void* ctx, const uint32_t done, const uint32_t total) {
  static_cast<IndexEvents*>(ctx)->progress.emplace_back(done, total);
}
bool stopIndexing(void* ctx) {
  const auto* events = static_cast<IndexEvents*>(ctx);
  return events->stopAfter > 0 && !events->progress.empty() && events->progress.back().first >= events->stopAfter;
}
DictLookupCallbacks indexCallbacks(IndexEvents& events) {
  DictLookupCallbacks cbs;
  cbs.ctx = &events;
  cbs.onIndexProgress = recordIndexProgress;
  cbs.shouldCancel = stopIndexing;
  return cbs;
}
}  // namespace

TEST_F(DictionaryLookup, IndexingReportsProgressOverTheWholeIndexOnce) {
  std::vector<std::string> words;
  for (int i = 0; i < 6000; ++i) words.push_back("mot" + std::to_string(100000 + i));
  index(words);
  const auto size = static_cast<uint32_t>(files["/test.idx"].size());
  ASSERT_GT(size, 64u * 1024u);
  EXPECT_TRUE(Dictionary::needsQuickIndexIn("/test"));

  IndexEvents events;
  ASSERT_TRUE(Dictionary::prepareQuickIndexIn("/test", indexCallbacks(events)));
  ASSERT_GE(events.progress.size(), size / (32u * 1024u));
  for (size_t i = 0; i < events.progress.size(); ++i) {
    EXPECT_EQ(events.progress[i].second, size);
    if (i > 0) EXPECT_GT(events.progress[i].first, events.progress[i - 1].first);
  }
  EXPECT_EQ(events.progress.back().first, size);
  EXPECT_FALSE(Dictionary::needsQuickIndexIn("/test"));

  // Already indexed: nothing to scan, nothing reported, the lookup works.
  IndexEvents again;
  ASSERT_TRUE(Dictionary::prepareQuickIndexIn("/test", indexCallbacks(again)));
  EXPECT_TRUE(again.progress.empty());
  EXPECT_EQ(lookup("mot105999").headword, "mot105999");
}

TEST_F(DictionaryLookup, SynonymsCountInTheSameProgress) {
  std::vector<std::string> words;
  for (int i = 0; i < 3000; ++i) words.push_back("mot" + std::to_string(100000 + i));
  index(words);
  std::string syn;
  for (int i = 0; i < 3000; ++i) {
    syn += "alt" + std::to_string(100000 + i);
    syn.push_back('\0');
    be32(syn, static_cast<uint32_t>(i));
  }
  files["/test.syn"] = syn;
  const auto total = static_cast<uint32_t>(files["/test.idx"].size() + syn.size());
  IndexEvents events;
  ASSERT_TRUE(Dictionary::prepareQuickIndexIn("/test", indexCallbacks(events)));
  for (const auto& step : events.progress) EXPECT_EQ(step.second, total);
  EXPECT_EQ(events.progress.back().first, total);
  EXPECT_TRUE(files.count("/test.syn.qidx"));
  EXPECT_FALSE(Dictionary::needsQuickIndexIn("/test"));
}

TEST_F(DictionaryLookup, StoppedIndexingLeavesNoIndexAndTheFirstLookupFinishesIt) {
  std::vector<std::string> words;
  for (int i = 0; i < 6000; ++i) words.push_back("mot" + std::to_string(100000 + i));
  index(words);
  IndexEvents events;
  events.stopAfter = 32u * 1024u;
  EXPECT_FALSE(Dictionary::prepareQuickIndexIn("/test", indexCallbacks(events)));
  EXPECT_FALSE(files.count("/test.qidx"));
  EXPECT_FALSE(files.count("/test.qidx.tmp"));
  EXPECT_TRUE(Dictionary::needsQuickIndexIn("/test"));
  // As before this lot: the first lookup builds the index and finds the word.
  ASSERT_TRUE(Dictionary::prepareQuickIndex());
  EXPECT_EQ(lookup("mot100042").headword, "mot100042");
}

TEST_F(DictionaryLookup, DesktopIndexNeedsNoQuickIndex) {
  index({"alpha", "beta", "gamma"}, "oft");
  EXPECT_FALSE(Dictionary::needsQuickIndexIn("/test"));
  EXPECT_FALSE(Dictionary::needsQuickIndexIn(""));
}

TEST_F(DictionaryLookup, BasePathInFolderNeedsExactlyOneIdx) {
  files["/.dictionaries/fr/dict-data.idx"] = "x";
  files["/.dictionaries/fr/dict-data.ifo"] = "x";
  files["/.dictionaries/fr/._dict-data.idx"] = "x";  // macOS metadata
  EXPECT_EQ(Dictionary::basePathInFolder("/.dictionaries/fr"), "/.dictionaries/fr/dict-data");
  files["/.dictionaries/fr/other.idx"] = "x";
  EXPECT_EQ(Dictionary::basePathInFolder("/.dictionaries/fr"), "");
  EXPECT_EQ(Dictionary::basePathInFolder("/.dictionaries/none"), "");
}
