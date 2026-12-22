// The FreeInk progressive JPEG decoder as OrbitInk patches it (SDK patch 0008):
// full and reduced scales against djpeg's luma, header probing, and the failure
// paths a book image can take (baseline, corrupt, truncated, oversized, stopped).
#include <ProgressiveJpeg.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {
using freeink::ProgressiveJpeg;
using Status = ProgressiveJpeg::Status;

std::vector<uint8_t> readFile(const std::string& name) {
  std::vector<uint8_t> data;
  FILE* f = fopen((std::string(PJ_FIXTURE_DIR) + "/" + name).c_str(), "rb");
  if (!f) return data;
  uint8_t buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) data.insert(data.end(), buf, buf + n);
  fclose(f);
  return data;
}

struct Gray {
  int width = 0, height = 0;
  std::vector<uint8_t> pixels;
};

// "P5 <w> <h> <max>" then one whitespace byte; pixel bytes may look like whitespace.
Gray readPgm(const std::string& name) {
  const auto data = readFile(name);
  Gray out;
  size_t pos = 0;
  std::string fields[4];
  for (auto& field : fields) {
    while (pos < data.size() && isspace(data[pos])) ++pos;
    while (pos < data.size() && !isspace(data[pos])) field += static_cast<char>(data[pos++]);
  }
  if (fields[0] != "P5") return out;
  out.width = atoi(fields[1].c_str());
  out.height = atoi(fields[2].c_str());
  out.pixels.assign(data.begin() + static_cast<long>(pos) + 1, data.end());
  out.pixels.resize(static_cast<size_t>(out.width) * out.height);
  return out;
}

// Each s x s square of the full luma (edges replicated): what a 1/s decode approximates.
Gray boxAverage(const Gray& in, int s) {
  Gray out{(in.width + s - 1) / s, (in.height + s - 1) / s, {}};
  out.pixels.resize(static_cast<size_t>(out.width) * out.height);
  for (int oy = 0; oy < out.height; ++oy)
    for (int ox = 0; ox < out.width; ++ox) {
      int total = 0;
      for (int dy = 0; dy < s; ++dy)
        for (int dx = 0; dx < s; ++dx)
          total += in.pixels[std::min(oy * s + dy, in.height - 1) * in.width + std::min(ox * s + dx, in.width - 1)];
      out.pixels[oy * out.width + ox] = static_cast<uint8_t>((total + s * s / 2) / (s * s));
    }
  return out;
}

struct Source {
  const std::vector<uint8_t>* data;
  size_t pos = 0;
  static int32_t read(void* ctx, uint8_t* dst, uint32_t n) {
    auto* src = static_cast<Source*>(ctx);
    const size_t left = src->data->size() - src->pos;
    const size_t count = n < left ? n : left;
    memcpy(dst, src->data->data() + src->pos, count);
    src->pos += count;
    return static_cast<int32_t>(count);
  }
};

struct Rows {
  Gray image;
  int nextRow = 0;
  int stopAt = -1;
  static bool row(void* user, uint16_t y, const uint8_t* row, uint16_t width) {
    auto* rows = static_cast<Rows*>(user);
    EXPECT_EQ(y, rows->nextRow);
    EXPECT_EQ(width, rows->image.width);
    if (rows->stopAt == y) return false;
    rows->image.pixels.insert(rows->image.pixels.end(), row, row + width);
    ++rows->nextRow;
    return true;
  }
};

Status decode(const std::vector<uint8_t>& jpeg, int scale, Gray& out, int stopAt = -1) {
  ProgressiveJpeg pj;
  Source src{&jpeg};
  const Status begun = pj.begin(Source::read, &src, static_cast<uint8_t>(scale));
  if (begun != Status::Ok) return begun;
  Rows rows;
  rows.image.width = pj.outWidth();
  rows.image.height = pj.outHeight();
  rows.stopAt = stopAt;
  src.pos = 0;
  const Status status = pj.decode(Source::read, &src, Rows::row, &rows);
  out = rows.image;
  if (status == Status::Ok) {
    EXPECT_EQ(rows.nextRow, rows.image.height);
  }
  return status;
}

void expectClose(const Gray& got, const Gray& want, double maxMean, int maxPeak) {
  ASSERT_EQ(got.width, want.width);
  ASSERT_EQ(got.height, want.height);
  ASSERT_EQ(got.pixels.size(), want.pixels.size());
  long total = 0;
  int peak = 0;
  for (size_t i = 0; i < got.pixels.size(); ++i) {
    const int d = std::abs(got.pixels[i] - want.pixels[i]);
    total += d;
    peak = std::max(peak, d);
  }
  const double mean = static_cast<double>(total) / got.pixels.size();
  EXPECT_LE(mean, maxMean);
  EXPECT_LE(peak, maxPeak);
}

TEST(ProgressiveJpeg, FullScaleMatchesDjpegLuma) {
  for (const char* name : {"scene-420", "gray-restart"}) {
    SCOPED_TRACE(name);
    Gray got;
    ASSERT_EQ(decode(readFile(std::string(name) + ".jpg"), 1, got), Status::Ok);
    expectClose(got, readPgm(std::string(name) + ".pgm"), 0.5, 2);
  }
}

TEST(ProgressiveJpeg, ReducedScalesAreTheAreaAverageOfTheFullDecode) {
  const auto jpeg = readFile("scene-420.jpg");
  const Gray full = readPgm("scene-420.pgm");
  // 1/8 keeps the block means exactly; 1/2 and 1/4 lose the dropped frequencies,
  // which hard edges and 1-pixel lines in the synthetic scene show most.
  const struct {
    int scale;
    double mean;
    int peak;
  } cases[] = {{2, 4.0, 90}, {4, 3.0, 90}, {8, 1.0, 2}};
  for (const auto& c : cases) {
    SCOPED_TRACE(c.scale);
    Gray got;
    ASSERT_EQ(decode(jpeg, c.scale, got), Status::Ok);
    expectClose(got, boxAverage(full, c.scale), c.mean, c.peak);
  }
}

TEST(ProgressiveJpeg, ProbeReadsTheFrameHeaderOnly) {
  const auto jpeg = readFile("scene-420.jpg");
  Source src{&jpeg};
  uint16_t w = 0, h = 0;
  uint8_t hmax = 0, vmax = 0;
  ASSERT_EQ(ProgressiveJpeg::probe(Source::read, &src, &w, &h, &hmax, &vmax), Status::Ok);
  EXPECT_EQ(w, 120);
  EXPECT_EQ(h, 90);
  EXPECT_EQ(hmax, 2);
  EXPECT_EQ(vmax, 2);
  EXPECT_LT(src.pos, jpeg.size());
}

TEST(ProgressiveJpeg, StoreShrinksWithTheScale) {
  // 4:2:0 frame of 128 x 64: 16 x 8 luma blocks, MCU-padded.
  const size_t blocks = 16 * 8;
  EXPECT_EQ(ProgressiveJpeg::storeBytes(128, 64, 2, 2, 1), blocks * 128);
  EXPECT_EQ(ProgressiveJpeg::storeBytes(128, 64, 2, 2, 2), blocks * 40);
  EXPECT_EQ(ProgressiveJpeg::storeBytes(128, 64, 2, 2, 4), blocks * 16);
  EXPECT_EQ(ProgressiveJpeg::storeBytes(128, 64, 2, 2, 8), blocks * 10);
}

TEST(ProgressiveJpeg, BaselineAndUnknownScalesAreRefused) {
  const auto baseline = readFile("baseline.jpg");
  Gray got;
  EXPECT_EQ(decode(baseline, 1, got), Status::Unsupported);
  Source src{&baseline};
  uint16_t w, h;
  uint8_t hmax, vmax;
  EXPECT_EQ(ProgressiveJpeg::probe(Source::read, &src, &w, &h, &hmax, &vmax), Status::Unsupported);
  EXPECT_EQ(decode(readFile("scene-420.jpg"), 3, got), Status::Unsupported);
}

TEST(ProgressiveJpeg, TruncatedStreamsDecodeWhatArrived) {
  const auto jpeg = readFile("scene-420.jpg");
  for (size_t keep : {jpeg.size() / 2, jpeg.size() - 3}) {
    SCOPED_TRACE(keep);
    const std::vector<uint8_t> cut(jpeg.begin(), jpeg.begin() + static_cast<long>(keep));
    Gray got;
    EXPECT_EQ(decode(cut, 2, got), Status::Ok);
    EXPECT_EQ(got.pixels.size(), static_cast<size_t>(got.width) * got.height);
  }
  // Cut inside the headers: nothing to decode.
  const std::vector<uint8_t> header(jpeg.begin(), jpeg.begin() + 40);
  Gray got;
  EXPECT_NE(decode(header, 2, got), Status::Ok);
}

TEST(ProgressiveJpeg, CorruptEntropyDataNeverEscapesTheImage) {
  // Run under the sanitizers job too: any flipped byte must leave a status and rows
  // inside the frame, never an out-of-bounds coefficient or row write.
  const auto jpeg = readFile("scene-420.jpg");
  std::mt19937 rnd(7);
  for (int trial = 0; trial < 200; ++trial) {
    auto bad = jpeg;
    for (int flips = 0; flips < 4; ++flips)
      bad[200 + rnd() % (bad.size() - 200)] ^= static_cast<uint8_t>(1 + rnd() % 255);
    Gray got;
    const Status status = decode(bad, 1 << (trial % 4), got);
    if (status == Status::Ok) {
      EXPECT_EQ(got.pixels.size(), static_cast<size_t>(got.width) * got.height);
    }
  }
}

TEST(ProgressiveJpeg, OversizedFrameIsOutOfMemoryNotACrash) {
  auto jpeg = readFile("scene-420.jpg");
  // SOF2 marker, then length (2), precision (1), height (2), width (2).
  for (size_t i = 0; i + 8 < jpeg.size(); ++i)
    if (jpeg[i] == 0xFF && jpeg[i + 1] == 0xC2) {
      jpeg[i + 5] = jpeg[i + 7] = 0xFF;
      jpeg[i + 6] = jpeg[i + 8] = 0xF0;
      break;
    }
  Gray got;
  EXPECT_EQ(decode(jpeg, 1, got), Status::OutOfMemory);
}

TEST(ProgressiveJpeg, RowCallbackCanStopTheDecode) {
  Gray got;
  EXPECT_EQ(decode(readFile("scene-420.jpg"), 2, got, 5), Status::Stopped);
  EXPECT_EQ(got.pixels.size(), static_cast<size_t>(5) * got.width);
}

}  // namespace
