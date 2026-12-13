#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

#include "AssetCatalog.h"

namespace {
using namespace AssetCatalog;
const std::string hash(64, 'a');
const std::string oldHash(64, 'b');
const std::string revision(40, 'c');
std::string entry(const std::string& code = "de") {
  return "{\"code\":\"" + code + "\",\"bytes\":1,\"sha256\":\"" + hash + "\"}";
}
std::string catalog(const std::string& entries = entry()) {
  return "{\"schema\":1,\"kind\":\"hyphenation\",\"channel\":\"stable\",\"revision\":\"" + revision +
         "\",\"format\":1,\"requires\":0,\"notices\":\"notices.json\",\"sources\":\"sources.json\",\"entries\":[" +
         entries + "]}";
}
std::string replace(std::string input, const std::string& from, const std::string& to) {
  const auto found = input.find(from);
  EXPECT_NE(found, std::string::npos);
  if (found != std::string::npos) input.replace(found, from.size(), to);
  return input;
}
bool parse(const std::string& input, const Options& options = {}, size_t chunk = 1) {
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, options);
  for (size_t i = 0; i < input.size(); i += chunk) {
    if (!parser.feed(input.data() + i, std::min(chunk, input.size() - i))) return false;
  }
  return parser.finish();
}
std::string fixture(const char* name) {
  std::ifstream file(std::string(ASSET_FIXTURE_DIR) + "/" + name);
  return std::string(std::istreambuf_iterator<char>(file), {});
}

TEST(AssetCatalog, SelectedAssetKeepsContractsAfterCatalogRelease) {
  auto full = std::make_unique<Catalog>();
  Selection selected;
  {
    Parser parser(*full, {});
    const auto json = catalog(entry("de"));
    ASSERT_TRUE(parser.feed(json.data(), json.size()));
    ASSERT_TRUE(parser.finish());
    static_cast<Metadata&>(selected) = *full;
    selected.entry = full->entries[0];
  }
  full.reset();
  EXPECT_EQ(selected.channel, Channel::Stable);
  EXPECT_STREQ(selected.entry.code, "de");
  char path[MAX_CATALOG_PATH];
  ASSERT_TRUE(immutableAssetPath(selected, selected.entry, path, sizeof(path)));
  EXPECT_EQ(std::string(path), "snapshots/" + revision + "/hyphenation/" + hash + ".cphyph");
}

TEST(AssetCatalog, FinnishSupplementKeepsLegacyDiscoveryAndValidationSeparate) {
  Options options;
  options.finnishSupplement = true;
  char path[MAX_CATALOG_PATH];
  EXPECT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/stable/hyphenation/fi.json");
  EXPECT_TRUE(parse(catalog(entry("fi")), options));
  EXPECT_FALSE(parse(catalog(entry("de")), options));
  EXPECT_FALSE(parse(catalog(entry("fi") + "," + entry("fi")), options));
  EXPECT_FALSE(parse(catalog(entry("fi"))));
  EXPECT_TRUE(parse(catalog(entry("de"))));
}

TEST(AssetCatalog, DiscoveryPathsKeepChannelsSeparate) {
  char path[MAX_CATALOG_PATH];
  Options options;
  options.expectedChannel = Channel::Rc;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/rc/hyphenation.json");
  options.expectedChannel = Channel::Stable;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/stable/hyphenation.json");
}
TEST(AssetCatalog, DiscoveryPathsRejectShortBuffers) {
  char path[MAX_CATALOG_PATH];
  Options options;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  const size_t length = std::strlen(path);
  EXPECT_FALSE(catalogPath(options, path, length));
  EXPECT_STREQ(path, "");
  EXPECT_TRUE(catalogPath(options, path, length + 1));
  EXPECT_FALSE(catalogPath(options, nullptr, sizeof(path)));
  EXPECT_FALSE(catalogPath(options, path, 0));
}

TEST(AssetCatalog, ValidBytewiseAndEveryChunkBoundary) {
  const auto input = catalog();
  for (size_t chunk = 1; chunk <= input.size(); ++chunk) EXPECT_TRUE(parse(input, {}, chunk)) << chunk;
  EXPECT_TRUE(parse(catalog("")));
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  EXPECT_TRUE(parser.finish());
  EXPECT_EQ(output->count, 1u);
  EXPECT_STREQ(output->entries[0].code, "de");
  EXPECT_EQ(output->entries[0].bytes, 1u);
  EXPECT_STREQ(output->revision, revision.c_str());
  EXPECT_EQ(parser.receivedBytes(), input.size());
  EXPECT_FALSE(parser.feed("", 0));
}
TEST(AssetCatalog, ProducerFixtures) {
  const auto hyphenation = fixture("hyphenation.json");
  ASSERT_FALSE(hyphenation.empty());
  EXPECT_TRUE(parse(hyphenation));
}
TEST(AssetCatalog, FieldOrderIsIndependent) {
  auto input = catalog();
  const auto at = input.find(",\"entries\":");
  input = "{" + input.substr(at + 1, input.size() - at - 2) + "," + input.substr(1, at - 1) + "}";
  EXPECT_TRUE(parse(input));
  EXPECT_TRUE(parse(catalog("{\"sha256\":\"" + hash + "\",\"bytes\":262144,\"code\":\"de\"}")));
}
TEST(AssetCatalog, TruncationAtEveryByteFailsAndErrorIsSticky) {
  const auto input = catalog();
  for (size_t i = 0; i < input.size(); ++i) EXPECT_FALSE(parse(input.substr(0, i))) << i;
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  EXPECT_FALSE(parser.feed("!", 1));
  const char* error = parser.error();
  EXPECT_FALSE(parser.feed(input.data(), input.size()));
  EXPECT_FALSE(parser.finish());
  EXPECT_EQ(error, parser.error());
}
TEST(AssetCatalog, MalformedJsonAndWrongTypesFail) {
  const auto input = catalog();
  for (const auto* value : {"null", "true", "false", "[]", "{}", "\"1\"", "-1", "1.0", "1e0", "01", "+1", "1 1"})
    EXPECT_FALSE(parse(replace(input, "\"schema\":1", std::string("\"schema\":") + value))) << value;
  for (const auto* value : {"null", "true", "0", "{}", "\"\""})
    EXPECT_FALSE(parse(replace(input, "[" + entry() + "]", value))) << value;
  EXPECT_FALSE(parse(input + "{}"));
  EXPECT_FALSE(parse(input + "x"));
  EXPECT_FALSE(parse(replace(input, "]}", ",]}")));
  EXPECT_FALSE(parse(replace(input, "]}", "],}")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1,", "\"bytes\":1,,")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1", "\"bytes\" 1")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1", "\"bytes\":1e2")));
  EXPECT_FALSE(parse(replace(input, "\"de\"", "[\"de\"]")));
  EXPECT_FALSE(parse(replace(input, "\"de\"", "{\"a\":{\"b\":{\"c\":1}}}")));
  EXPECT_FALSE(parse("\xef\xbb\xbf" + input));
  EXPECT_FALSE(parse(std::string(10000, '[')));
}
TEST(AssetCatalog, RequiredDuplicateUnknownAndForbiddenFields) {
  const auto input = catalog();
  for (const auto* key :
       {"schema", "kind", "channel", "revision", "format", "requires", "notices", "sources", "entries"}) {
    const auto start = input.find(std::string("\"") + key + "\":");
    const auto end = input.find(',', start);
    auto removed = input;
    if (std::string(key) == "entries")
      removed.erase(start - 1, input.size() - start);
    else
      removed.erase(start, end - start + 1);
    EXPECT_FALSE(parse(removed)) << key;
  }
  for (const auto* field : {"\"schema\":1", "\"sc\\u0068ema\":1", "\"extra\":1", "\"source\":\"x\"", "\"keyset\":\"x\"",
                            "\"01234567890123456789012345678901\":1"})
    EXPECT_FALSE(parse("{" + std::string(field) + "," + input.substr(1))) << field;
  for (const auto* field :
       {"\"code\":\"de\"", "\"bytes\":1", "\"sha256\":\"x\"", "\"name\":\"Deutsch\"", "\"url\":\"x\""})
    EXPECT_FALSE(parse(catalog("{" + std::string(field) + "," + entry().substr(1)))) << field;
  EXPECT_FALSE(parse(catalog("{}")));
}
TEST(AssetCatalog, CompatibilityAndRegistryFailClosed) {
  const auto input = catalog();
  for (const auto* field : {"schema", "format"})
    EXPECT_FALSE(parse(replace(input, std::string("\"") + field + "\":1", std::string("\"") + field + "\":2")));
  EXPECT_FALSE(parse(replace(input, "\"requires\":0", "\"requires\":1")));
  EXPECT_FALSE(parse(replace(input, "stable", "rc")));
  Options rc;
  rc.expectedChannel = Channel::Rc;
  EXPECT_TRUE(parse(replace(input, "stable", "rc"), rc));
  EXPECT_FALSE(parse(replace(input, "hyphenation", "translation")));
  for (const auto* code :
       {"en", "EN", "De", "nl", "", "../de", "a/b", "1de", "de.de", "de%2f", "é", "abcdefghijklmnopqrstuvwxyzabcdef"})
    EXPECT_FALSE(parse(catalog(entry(code)))) << code;
}
TEST(AssetCatalog, SizeAndHashBounds) {
  for (const auto* number : {"0", "262145", "4294967295", "4294967296", "999999999999999999999"})
    EXPECT_FALSE(parse(replace(catalog(), "\"bytes\":1", std::string("\"bytes\":") + number))) << number;
  EXPECT_TRUE(parse(replace(catalog(), "\"bytes\":1", "\"bytes\":262144")));
  for (const auto& bad : {std::string(63, 'a'), std::string(65, 'a'), std::string(64, 'A'), std::string(64, 'g')})
    EXPECT_FALSE(parse(replace(catalog(), hash, bad)));
  EXPECT_FALSE(parse(replace(catalog(), revision, std::string(40, 'C'))));
  for (const auto* bad : {"../notices.json", "https://evil/notices.json", "NOTICES.json"})
    EXPECT_FALSE(parse(replace(catalog(), "notices.json", bad)));
}
TEST(AssetCatalog, EntryCountCollisionAndTotalBodyCaps) {
  std::string entries;
  for (const auto* code : {"fr", "de", "ru", "es", "it", "pl", "pt", "sv", "uk"}) {
    if (!entries.empty()) entries += ',';
    entries += entry(code);
  }
  EXPECT_TRUE(parse(catalog(entries)));
  EXPECT_FALSE(parse(catalog(entries + ',' + entry("fr"))));
  EXPECT_FALSE(parse(catalog(entry() + ',' + entry())));
  auto exact = catalog();
  exact.resize(MAX_CATALOG_BYTES, ' ');
  EXPECT_TRUE(parse(exact));
  EXPECT_FALSE(parse(exact + ' '));
  EXPECT_FALSE(parse(exact + ' ', {}, exact.size() + 1));
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  EXPECT_TRUE(parser.feed(nullptr, 0));
  EXPECT_FALSE(parser.feed(nullptr, 1));
  EXPECT_LT(sizeof(Catalog) + sizeof(Parser), 16384u);
}
TEST(AssetCatalog, UnicodeEscapesAndDecodedIdentity) {
  EXPECT_TRUE(parse(replace(catalog(), "\"de\"", "\"\\u0064e\"")));
  EXPECT_FALSE(parse(catalog(entry("de") + ',' + entry("\\u0064e"))));
  for (const auto& code :
       {std::string("\\ud800"), std::string("\\u0000"), std::string("\xc0\x80"), std::string("\x80")})
    EXPECT_FALSE(parse(catalog(entry(code)))) << code;
}
TEST(AssetCatalog, PreviousHashClassificationAndImmutablePath) {
  const auto withPrevious = replace(entry(), "}", ",\"previous\":\"" + oldHash + "\"}");
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  const auto input = catalog(withPrevious);
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  EXPECT_EQ(classifySource(output->entries[0], hash.c_str()), SourceStatus::Current);
  EXPECT_EQ(classifySource(output->entries[0], oldHash.c_str()), SourceStatus::Previous);
  EXPECT_EQ(classifySource(output->entries[0], std::string(64, 'c').c_str()), SourceStatus::Different);
  EXPECT_EQ(classifySource(output->entries[0], nullptr), SourceStatus::Different);
  EXPECT_EQ(classifySource(output->entries[0], ""), SourceStatus::Different);
  char path[160];
  ASSERT_TRUE(immutableAssetPath(*output, output->entries[0], path, sizeof(path)));
  EXPECT_EQ(std::string(path), "snapshots/" + revision + "/hyphenation/" + hash + ".cphyph");
  const size_t length = std::strlen(path);
  EXPECT_FALSE(immutableAssetPath(*output, output->entries[0], path, length));
  EXPECT_STREQ(path, "");
  EXPECT_TRUE(immutableAssetPath(*output, output->entries[0], path, length + 1));
  EXPECT_FALSE(parse(catalog(replace(withPrevious, oldHash, hash))));
  EXPECT_FALSE(
      parse(catalog(replace(withPrevious, "\"previous\":\"" + oldHash + "\"", "\"previous\":[\"" + oldHash + "\"]"))));
}
}  // namespace
