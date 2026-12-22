// The FreeInk tone mapper's options as OrbitInk patches them (SDK patch 0009):
// a panel's own levels, Sierra Lite serpentine, a share of the error, paper snap.
#include <ImageToneMapper.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace {
using freeink::ImageToneMapper;

struct Output {
  int rows = 0;
  std::vector<uint8_t> levels;
  static void sink(void* context, int y, const uint8_t* row, int width) {
    auto& out = *static_cast<Output*>(context);
    EXPECT_EQ(y, out.rows++);
    out.levels.insert(out.levels.end(), row, row + width);
  }
};

constexpr uint8_t kA4Levels[4] = {0, 87, 168, 255};

std::vector<uint8_t> map(const std::vector<uint8_t>& gray, int w, int h, int numLevels,
                         const ImageToneMapper::Options* options) {
  ImageToneMapper mapper;
  Output out;
  const bool begun = options ? mapper.begin(w, h, w, h, numLevels, Output::sink, &out, *options)
                             : mapper.begin(w, h, w, h, numLevels, Output::sink, &out);
  EXPECT_TRUE(begun);
  for (int y = 0; y < h; ++y) mapper.addSourceRow(&gray[static_cast<size_t>(y) * w]);
  mapper.finish();
  EXPECT_EQ(out.rows, h);
  return out.levels;
}

ImageToneMapper::Options a4Options() {
  ImageToneMapper::Options options;
  options.levels = kA4Levels;
  options.diffusion = ImageToneMapper::Diffusion::SierraLite;
  options.serpentine = true;
  options.paperSnap = 8;
  return options;
}

double shownMean(const std::vector<uint8_t>& levels, const uint8_t* luminance) {
  double total = 0;
  for (uint8_t level : levels) total += luminance[level];
  return total / levels.size();
}

std::vector<uint8_t> flat(int w, int h, uint8_t gray) { return std::vector<uint8_t>(static_cast<size_t>(w) * h, gray); }

TEST(ImageToneMapperOptions, DefaultOptionsKeepTheOriginalMapper) {
  std::vector<uint8_t> ramp(64 * 16);
  for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = static_cast<uint8_t>((i % 64) * 4 + (i / 64) % 3);
  const ImageToneMapper::Options defaults;
  EXPECT_EQ(map(ramp, 64, 16, 4, nullptr), map(ramp, 64, 16, 4, &defaults));
  EXPECT_EQ(map(ramp, 64, 16, 2, nullptr), map(ramp, 64, 16, 2, &defaults));
}

TEST(ImageToneMapperOptions, PanelLevelsKeepEachAreaAtItsSourceGray) {
  const auto options = a4Options();
  // A gray the panel shows exactly prints as that level alone.
  for (int level = 1; level < 3; ++level) {
    const auto out = map(flat(32, 32, kA4Levels[level]), 32, 32, 4, &options);
    for (uint8_t v : out) EXPECT_EQ(v, level);
  }
  // Grays between levels mix the two around them, at the source average.
  for (int gray : {40, 128, 200}) {
    SCOPED_TRACE(gray);
    const auto out = map(flat(48, 48, static_cast<uint8_t>(gray)), 48, 48, 4, &options);
    EXPECT_NEAR(shownMean(out, kA4Levels), gray, 2.0);
  }
}

TEST(ImageToneMapperOptions, PaperSnapLeavesPaperAndInkWithoutDots) {
  const auto options = a4Options();
  for (uint8_t v : map(flat(24, 24, 248), 24, 24, 4, &options)) EXPECT_EQ(v, 3);
  for (uint8_t v : map(flat(24, 24, 7), 24, 24, 4, &options)) EXPECT_EQ(v, 0);
  // Just outside the snap distance the gray is still dithered, not whitened.
  const auto light = map(flat(24, 24, 240), 24, 24, 4, &options);
  EXPECT_NEAR(shownMean(light, kA4Levels), 240, 2.0);
  EXPECT_NE(std::count(light.begin(), light.end(), 2), 0);
}

TEST(ImageToneMapperOptions, SerpentineSierraLiteFollowsAGradient) {
  const int w = 96, h = 24;
  std::vector<uint8_t> ramp(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) ramp[static_cast<size_t>(y) * w + x] = static_cast<uint8_t>(16 + x * 2);
  const auto options = a4Options();
  const auto out = map(ramp, w, h, 4, &options);
  // Column bands of 16 keep their own average on the panel.
  for (int band = 0; band < w / 16; ++band) {
    double shown = 0, source = 0;
    for (int y = 0; y < h; ++y)
      for (int x = band * 16; x < band * 16 + 16; ++x) {
        shown += kA4Levels[out[static_cast<size_t>(y) * w + x]];
        source += ramp[static_cast<size_t>(y) * w + x];
      }
    EXPECT_NEAR(shown / (16 * h), source / (16 * h), 6.0) << "band " << band;
  }
}

TEST(ImageToneMapperOptions, PartialErrorShareGivesFewerTransitions) {
  const int w = 64, h = 64;
  const auto gray = flat(w, h, 60);
  auto full = a4Options();
  full.paperSnap = 0;
  auto light = full;
  light.errorShare = 128;
  const auto transitions = [w](const std::vector<uint8_t>& out) {
    int n = 0;
    for (size_t i = 1; i < out.size(); ++i) n += (i % w) != 0 && out[i] != out[i - 1];
    return n;
  };
  const auto fullOut = map(gray, w, h, 4, &full);
  const auto lightOut = map(gray, w, h, 4, &light);
  EXPECT_NEAR(shownMean(fullOut, kA4Levels), 60, 2.0);
  EXPECT_LE(transitions(lightOut), transitions(fullOut));
}

TEST(ImageToneMapperOptions, SixteenEvenLevelsReachWhite) {
  ImageToneMapper::Options options;
  options.diffusion = ImageToneMapper::Diffusion::SierraLite;
  for (uint8_t v : map(flat(8, 8, 255), 8, 8, 16, &options)) EXPECT_EQ(v, 15);
  for (uint8_t v : map(flat(8, 8, 0), 8, 8, 16, &options)) EXPECT_EQ(v, 0);
  for (uint8_t v : map(flat(8, 8, 17), 8, 8, 16, &options)) EXPECT_EQ(v, 1);
}

TEST(ImageToneMapperOptions, InvalidOptionsAreRefused) {
  ImageToneMapper mapper;
  Output out;
  ImageToneMapper::Options options;
  const uint8_t notIncreasing[4] = {0, 120, 120, 255};
  options.levels = notIncreasing;
  EXPECT_FALSE(mapper.begin(4, 4, 4, 4, 4, Output::sink, &out, options));
  options.levels = kA4Levels;
  options.errorShare = 257;
  EXPECT_FALSE(mapper.begin(4, 4, 4, 4, 4, Output::sink, &out, options));
  options.errorShare = 256;
  EXPECT_FALSE(mapper.begin(4, 4, 4, 4, 17, Output::sink, &out, ImageToneMapper::Options{}));
  EXPECT_TRUE(mapper.begin(4, 4, 4, 4, 4, Output::sink, &out, options));
}

}  // namespace
