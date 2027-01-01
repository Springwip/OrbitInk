#ifdef SIMULATOR
#include "UpstreamFeatureSmokeTest.h"

#include <Bitmap.h>
#include <BitmapHelpers.h>
#include <Epub.h>
#include <Epub/converters/ImageDecoderFactory.h>
#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>
#include <Txt.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "activities/boot_sleep/SleepActivity.h"

extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;

struct UpstreamFeatureSmokeTest {
  static void require(bool value, const char* message) {
    if (value) return;
    LOG_ERR("PORTTEST", "%s", message);
    std::_Exit(2);
  }
  static void capture(const char* name) {
    const char* output = std::getenv("ORBITINK_UPSTREAM_FEATURE_CAPTURES");
    if (!output) return;
    std::filesystem::create_directories(output);
    const auto path = std::filesystem::path(output) / (std::string(name) + ".pgm");
    FILE* image = std::fopen(path.c_str(), "wb");
    require(image != nullptr, "capture open");
    std::fprintf(image, "P5\n%d %d\n255\n", renderer.getScreenWidth(), renderer.getScreenHeight());
    for (int y = 0; y < renderer.getScreenHeight(); ++y)
      for (int x = 0; x < renderer.getScreenWidth(); ++x) std::fputc(renderer.isPixelBlack(x, y) ? 0 : 255, image);
    require(std::fclose(image) == 0, "capture close");
  }
  // Page Overlay PNGs of 1, 2 and 4 bits a pixel, the depths image editors save drawings in.
  // The left half is black and the right half white; the last fixture is transparent on the left
  // and dark on the right.
  static void checkPackedPngOverlays(SleepActivity& sleep) {
    renderer.setOrientation(GfxRenderer::Portrait);
    const int x = renderer.getScreenWidth() / 2, y = renderer.getScreenHeight() / 2;
    constexpr int offset = 40;  // the fixtures are 160 pixels wide, drawn in the middle of the screen
    for (const char* name : {"gray1", "gray2", "palette4", "transparent2"}) {
      const std::string fixture = std::string("fs_/sleep-") + name + ".png";
      std::filesystem::copy_file(fixture, "fs_/sleep.png", std::filesystem::copy_options::overwrite_existing);
      sleep.renderOverlaySleepScreen();
      capture(name);
      const bool leftBlack = std::string(name) != "transparent2";
      require(renderer.isPixelBlack(x - offset, y) == leftBlack, "packed PNG overlay left half");
      require(renderer.isPixelBlack(x + offset, y) != leftBlack, "packed PNG overlay right half");
    }
  }
  // The Custom screen takes PNG and JPEG like BMP, and an unreadable one never keeps the reader
  // from drawing a sleep screen.
  static void checkPngAndJpegSleepImages(SleepActivity& sleep) {
    namespace fs = std::filesystem;
    renderer.setOrientation(GfxRenderer::Portrait);
    const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
    const auto shown = [&](const char* name) {
      require(renderer.isPixelBlack(w / 4, h / 2) && !renderer.isPixelBlack(w * 3 / 4, h / 2), name);
    };
    for (const char* path : {"/sleep-gray1.png", "/sleep-palette4.png", "/sleep-photo.jpg"}) {
      for (const auto mode : {CrossPointSettings::FIT, CrossPointSettings::CROP}) {
        SETTINGS.sleepScreenCoverMode = mode;
        for (int pass = 0; pass < 2; ++pass) {  // converted, then from its prepared copy
          renderer.clearScreen();
          require(sleep.renderCustomSleepImage(path), path);
          shown(path);
          require(renderer.isPixelBlack(0, 0) == (mode == CrossPointSettings::CROP), "sleep picture top edge");
        }
        capture((std::string(path + 1) + (mode == CrossPointSettings::CROP ? "-crop" : "-fit")).c_str());
      }
    }
    // The left half of this one is transparent: white, not black.
    require(sleep.renderCustomSleepImage("/sleep-transparent2.png"), "transparent sleep picture");
    require(!renderer.isPixelBlack(w / 4, h / 2) && renderer.isPixelBlack(w * 3 / 4, h / 2), "transparent is white");

    // A folder with two damaged pictures for one good photo, then none good at all.
    fs::remove("fs_/sleep.png");
    fs::create_directories("fs_/sleep");
    std::ofstream("fs_/sleep/a.png") << "not a picture";
    fs::copy_file("fs_/sleep-photo.jpg", "fs_/sleep/b.jpg");
    fs::resize_file("fs_/sleep/b.jpg", 100);  // stops inside its tables
    fs::copy_file("fs_/sleep-photo.jpg", "fs_/sleep/c.jpg");
    for (int i = 0; i < 6; ++i) {
      renderer.clearScreen();
      sleep.renderCustomSleepScreen();
      shown("a damaged picture gives way to the good one");
    }
    APP_STATE.favoriteSleepImagePath = "/sleep/c.jpg";
    sleep.renderCustomSleepScreen();
    shown("pinned JPEG");
    APP_STATE.favoriteSleepImagePath = "/sleep/b.jpg";
    fs::remove("fs_/sleep/c.jpg");
    sleep.renderCustomSleepScreen();
    require(sleep.hasMonochromeFrame() && renderer.isPixelBlack(0, 0) && renderer.isPixelBlack(w - 1, h - 1),
            "only damaged pictures: default sleep screen");
    APP_STATE.favoriteSleepImagePath.clear();
    for (const auto& entry : fs::directory_iterator("fs_" ORBITINK_DATA_DIR)) {
      require(entry.path().extension() != ".tmp", "no half-made sleep picture is left");
    }
  }
  static void runCustomSleepImages() {
    RenderLock lock;
    SETTINGS.sleepScreenCoverFilter = CrossPointSettings::BLACK_AND_WHITE;
    SleepActivity sleep(renderer, mappedInputManager, false);
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise}) {
      renderer.setOrientation(orientation);
      const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
      for (const auto mode : {CrossPointSettings::FIT, CrossPointSettings::CROP}) {
        SETTINGS.sleepScreenCoverMode = mode;
        require(sleep.renderCustomSleepImage("/sleep-test.bmp"), "custom sleep BMP render");
        // Fixture is a square, black on the left and white on the right. A crop
        // must fill the screen; Fit must leave centered white margins.
        require(renderer.isPixelBlack(w / 4, h / 2), "sleep image left half");
        require(!renderer.isPixelBlack(w * 3 / 4, h / 2), "sleep image right half");
        if (mode == CrossPointSettings::CROP) {
          require(renderer.isPixelBlack(0, 0) && renderer.isPixelBlack(w / 4, h - 1), "crop must reach edges");
        } else if (h > w) {
          require(!renderer.isPixelBlack(w / 4, 0) && !renderer.isPixelBlack(w / 4, h - 1), "fit vertical margins");
        } else {
          require(!renderer.isPixelBlack(0, h / 2) && !renderer.isPixelBlack(w - 1, h / 2), "fit horizontal margins");
        }
        const std::string name = std::string(orientation == GfxRenderer::Portrait ? "portrait-" : "landscape-") +
                                 (mode == CrossPointSettings::CROP ? "crop" : "fit");
        capture(name.c_str());
        require(sleep.renderCustomSleepImage("/sleep-test.bmp"), "cached custom sleep BMP render");
        require(renderer.isPixelBlack(w / 4, h / 2) && !renderer.isPixelBlack(w * 3 / 4, h / 2), "cached sleep pixels");
      }
    }
    // A replaced BMP can have exactly the same byte count and FAT timestamp.
    // Exercise the no-RTC case by preserving both while reversing its pixels.
    const std::filesystem::path source = "fs_/sleep-test.bmp";
    const auto timestamp = std::filesystem::last_write_time(source);
    const auto bytes = std::filesystem::file_size(source);
    std::filesystem::copy_file("fs_/sleep-replacement.bmp", source, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::last_write_time(source, timestamp);
    require(std::filesystem::file_size(source) == bytes, "replacement fixture size");
    renderer.setOrientation(GfxRenderer::Portrait);
    SETTINGS.sleepScreenCoverMode = CrossPointSettings::CROP;
    require(sleep.renderCustomSleepImage("/sleep-test.bmp"), "same-metadata replacement render");
    const int w = renderer.getScreenWidth(), h = renderer.getScreenHeight();
    require(!renderer.isPixelBlack(w / 4, h / 2) && renderer.isPixelBlack(w * 3 / 4, h / 2),
            "same-metadata replacement reused stale sleep BMP");
    capture("same-metadata-replacement");
    checkPackedPngOverlays(sleep);
    checkPngAndJpegSleepImages(sleep);
    LOG_INF("PORTTEST",
            "Simulator smoke test passed: custom sleep Fit/Crop, orientation, edges, cached redraws, packed PNGs, "
            "PNG and JPEG images");
    std::_Exit(0);
  }
  static void run() {
    RenderLock lock;
    require(CrossPointSettings::verifySleepScreenMigrationContract(), "sleep settings migration");
    {
      // The Library's cover of a book never opened: no index is built for it, a copied JPEG is
      // whole, and a book without a cover is remembered rather than parsed at every visit.
      Epub unopened("/jpeg.epub", ORBITINK_DATA_DIR);
      require(unopened.generateThumbBmpFromSource(42, 63, &renderer), "JPEG cover of an unopened book");
      require(!BookMetadataCache::exists(unopened.getCachePath()), "a cover built the whole book index");
      FsFile copied, original;
      require(Storage.openFileForRead("PORTTEST", unopened.getCachePath() + "/cover_src.jpg", copied) &&
                  Storage.openFileForRead("PORTTEST", "/cover.jpg", original) && copied.size() == original.size(),
              "copied JPEG cover size");
      uint8_t left[512], right[512];
      int count = 0;
      while ((count = original.read(left, sizeof(left))) > 0) {
        require(copied.read(right, sizeof(right)) == count && memcmp(left, right, count) == 0,
                "copied JPEG cover content");
      }
      copied.close();
      original.close();
      require(unopened.load(), "first opening still builds the index");
      require(BookMetadataCache::exists(unopened.getCachePath()), "index missing after the first opening");
      require(unopened.generateThumbBmpFromSource(83, 124, &renderer), "JPEG cover of an indexed book");

      Epub plain("/nocover.epub", ORBITINK_DATA_DIR);
      require(!plain.generateThumbBmpFromSource(42, 63, &renderer), "thumbnail of a book without a cover");
      require(Storage.exists(Epub::thumbFailurePath(plain.getThumbBmpPath(42, 63)).c_str()),
              "missing cover not remembered");
      require(!BookMetadataCache::exists(plain.getCachePath()), "a missing cover built the whole book index");
    }
    Epub book("/port.epub", ORBITINK_DATA_DIR);
    require(book.load(), "GIF EPUB load");
    require(book.generateCoverBmp(false, &renderer, 0), "GIF cover conversion");
    {
      // A cover converted before the panel reported its gray levels (EEGO A4: 0/87/168/255)
      // is replaced by the tagged copy and removed, not left on the card.
      const uint8_t even[4] = {0, 85, 170, 255};
      const uint8_t a4[4] = {0, 87, 168, 255};
      setPanelGrayLevels(even);
      const std::string untagged = book.getCoverBmpPath(false, ImageToneProfile::Even);
      require(book.generateCoverBmp(false, &renderer, 0, ImageToneProfile::Even), "Even cover before panel levels");
      require(Storage.exists(untagged.c_str()), "untagged Even cover written");
      setPanelGrayLevels(a4);
      const std::string tagged = book.getCoverBmpPath(false, ImageToneProfile::Even);
      require(tagged != untagged && tagged.find("_lv0057a8ff") != std::string::npos, "panel levels tag the cover name");
      require(book.generateCoverBmp(false, &renderer, 0, ImageToneProfile::Even), "Even cover for panel levels");
      require(Storage.exists(tagged.c_str()), "tagged Even cover written");
      require(!Storage.exists(untagged.c_str()), "superseded Even cover left on the card");
      // Same for a TXT book's cover (port.bmp beside port.txt, copied into its cache).
      setPanelGrayLevels(even);
      Txt text("/port.txt", ORBITINK_DATA_DIR);
      const std::string txtUntagged = text.getCoverBmpPath(ImageToneProfile::Even);
      require(text.generateCoverBmp(ImageToneProfile::Even) && Storage.exists(txtUntagged.c_str()),
              "TXT Even cover before panel levels");
      setPanelGrayLevels(a4);
      const std::string txtTagged = text.getCoverBmpPath(ImageToneProfile::Even);
      require(txtTagged != txtUntagged && text.generateCoverBmp(ImageToneProfile::Even) &&
                  Storage.exists(txtTagged.c_str()),
              "TXT Even cover for panel levels");
      require(!Storage.exists(txtUntagged.c_str()), "superseded TXT cover left on the card");
      setPanelGrayLevels(even);
    }
    FsFile invalidThumbnail;
    require(Storage.openFileForWrite("PORTTEST", book.getThumbBmpPath(120, 160), invalidThumbnail),
            "invalid thumbnail fixture");
    invalidThumbnail.print("invalid cached BMP");
    invalidThumbnail.close();
    require(book.generateThumbBmp(120, 160, &renderer), "GIF cropped thumbnail");
    require(book.generateAdaptiveThumbBmp(120, 160, &renderer), "GIF adaptive thumbnail");
    FsFile thumbnail;
    require(Storage.openFileForRead("PORTTEST", book.getThumbBmpPath(120, 160), thumbnail), "thumbnail open");
    Bitmap thumb(thumbnail);
    require(thumb.parseHeaders() == BmpReaderError::Ok && thumb.getWidth() == 120 && thumb.getHeight() == 160,
            "thumbnail dimensions");
    thumbnail.close();
    require(ImageDecoderFactory::isFormatSupported("/cover.GIF"), "GIF decoder admission");
    auto* decoder = ImageDecoderFactory::getDecoder("/cover.gif");
    require(decoder != nullptr, "GIF decoder creation");
    RenderConfig config{0, 0, 80, 80};
    config.useGrayscale = false;
    renderer.clearScreen();
    require(decoder->decodeToFramebuffer("/cover.gif", renderer, config), "inline GIF decode");
    require(!renderer.isPixelBlack(10, 40) && renderer.isPixelBlack(60, 40), "inline GIF pixel polarity");
    renderer.clearScreen();
    require(decoder->decodeToFramebuffer("/midtone.gif", renderer, config), "midtone GIF decode");
    int blackPixels = 0;
    for (int y = 0; y < 80; ++y)
      for (int x = 0; x < 80; ++x) blackPixels += renderer.isPixelBlack(x, y);
    require(blackPixels > 1600 && blackPixels < 4800, "grayscale-off GIF lost midtones");
    capture("gif-grayscale-off");
    {
      // beta.3 n° 12: in-book images dither to the panel's measured grays. A flat
      // 215 gray lies between the EEGO A4's light gray (168) and white: 9 of 16
      // Bayer cells white. The even quarter quantizer whitened 12 of 16.
      const uint8_t a4[4] = {0, 87, 168, 255};
      const auto whiteCells = [&](const char* image, const char* cache, const uint8_t (*levels)[4]) {
        auto* imageDecoder = ImageDecoderFactory::getDecoder(image);
        require(imageDecoder != nullptr, "light image decoder");
        RenderConfig light{0, 0, 16, 16};
        light.useExactDimensions = true;
        light.panelLevels = levels;
        light.cachePath = cache;
        Storage.remove(cache);
        renderer.clearScreen();
        require(imageDecoder->decodeToFramebuffer(image, renderer, light), "light image decode");
        FsFile file;
        require(Storage.openFileForRead("PORTTEST", cache, file), "light image cache written");
        uint8_t header[4] = {};
        require(file.read(header, 4) == 4 && (header[0] | header[1] << 8) == 16 && (header[2] | header[3] << 8) == 16,
                "light image cache header");
        uint8_t rows[16 * 4] = {};
        require(file.read(rows, sizeof(rows)) == static_cast<int>(sizeof(rows)), "light image cache pixels");
        file.close();
        int white = 0;
        for (const uint8_t byte : rows)
          for (int shift = 0; shift < 8; shift += 2) white += ((byte >> shift) & 3) == 3;
        return white;
      };
      // beta.6 images: PNG and JPEG go through the tone mapper (error diffusion
      // to the same levels), which keeps the 215 average with either set of
      // levels: 54 % white on the panel's, 53 % on even ones (170 and 255).
      for (const char* image : {"/light.gif", "/light.png", "/light.jpg"}) {
        const bool mapped = strcmp(image, "/light.gif") != 0;
        const int panel = whiteCells(image, "/n12-panel.pxc", &a4);
        const int even = whiteCells(image, "/n12-even.pxc", nullptr);
        LOG_INF("PORTTEST", "%s: %d white of 256 on panel levels, %d with the even quantizer", image, panel, even);
        require(panel >= 128 && panel <= 160, "in-book image not dithered to the panel's gray levels");
        require(mapped ? even >= 120 && even <= 150 : even >= 176, "even quantizer reference changed");
      }
      Storage.remove("/n12-panel.pxc");
      Storage.remove("/n12-even.pxc");
    }
    const auto originalOrientation = renderer.getOrientation();
    config.x = config.y = -10;
    for (const auto orientation : {GfxRenderer::Portrait, GfxRenderer::LandscapeClockwise,
                                   GfxRenderer::PortraitInverted, GfxRenderer::LandscapeCounterClockwise}) {
      renderer.setOrientation(orientation);
      renderer.clearScreen();
      require(decoder->decodeToFramebuffer("/cover.gif", renderer, config), "clipped GIF decode");
      require(!renderer.isPixelBlack(10, 30) && renderer.isPixelBlack(50, 30), "clipped GIF pixel position");
      require(!renderer.isPixelBlack(75, 30) && !renderer.isPixelBlack(50, 75), "GIF wrote outside image bounds");
    }
    renderer.setOrientation(originalOrientation);
    SETTINGS.sleepScreen = CrossPointSettings::COVER_OVERLAY;
    SETTINGS.sleepScreenCoverMode = CrossPointSettings::FIT;
    SETTINGS.sleepScreenCoverFilter = CrossPointSettings::BLACK_AND_WHITE;
    SleepActivity sleep(renderer, mappedInputManager, false, "/port.epub");
    const int width = renderer.getScreenWidth(), height = renderer.getScreenHeight();
    // Force only the renderer's absolute-plane state: native display capabilities
    // are deliberately false. This verifies session lifetime and mask pixels,
    // not panel waveform behavior.
    FsFile overlayFile, coverFile;
    require(Storage.openFileForRead("PORTTEST", "/overlay.bmp", overlayFile), "gray mask fixture open");
    require(Storage.openFileForRead("PORTTEST", book.getCoverBmpPath(false), coverFile), "gray cover open");
    Bitmap overlay(overlayFile), cover(coverFile);
    require(overlay.parseHeaders() == BmpReaderError::Ok && cover.parseHeaders() == BmpReaderError::Ok,
            "gray bitmap headers");
    const auto placement = sleep.prepareSleepBitmap(cover);
    renderer.absoluteGrayPlanes = true;
    for (const auto mode : {GfxRenderer::GRAYSCALE_LSB, GfxRenderer::GRAYSCALE_MSB}) {
      renderer.setRenderMode(mode);
      require(sleep.drawSleepBitmap(cover, placement), "filtered cover plane");
      require(renderer.grayPlanesAreAbsolute() && renderer.getRenderMode() == mode,
              "filtered cover cancelled grayscale session");
      require(overlay.rewindToData() == BmpReaderError::Ok, "gray mask rewind");
      require(renderer.drawBitmap(overlay, 0, 0, width, height, 0, 0, true), "gray mask draw");
      require(renderer.grayPlanesAreAbsolute() && renderer.getRenderMode() == mode,
              "BMP mask cancelled grayscale session");
      require(renderer.isPixelBlack(width / 4, height / 2), "midtone overlay was not a black mask");
      require(renderer.isPixelBlack(width * 3 / 4, height / 2) && !renderer.isPixelBlack(width / 4, height / 2 - 30),
              "mask transparency changed the cover");
    }
    renderer.setRenderMode(GfxRenderer::BW);
    overlayFile.close();
    coverFile.close();
    for (const auto* path : {"/overlay.bmp", "/overlay.png"}) {
      APP_STATE.favoriteSleepImagePath = path;
      sleep.renderCoverSleepScreen();
      capture(path + 1);
      require(renderer.isPixelBlack(width / 4, height / 2), "overlay mask missing on cover");
      require(renderer.isPixelBlack(width * 3 / 4, height / 2), "transparent overlay erased cover");
      require(!renderer.isPixelBlack(width / 4, height / 2 - 30), "cover white region corrupted");
    }
    APP_STATE.favoriteSleepImagePath.clear();
    sleep.renderCoverSleepScreen();
    require(!renderer.isPixelBlack(width / 4, height / 2), "missing overlay did not preserve plain cover");
    LOG_INF("PORTTEST", "GIF covers, thumbnails, inline pixels, cover overlays and settings migration passed");
    std::_Exit(0);
  }
};
bool tickUpstreamFeatureSmokeTest() {
  if (std::getenv("ORBITINK_SIMULATOR_SMOKE_CUSTOM_SLEEP_IMAGES")) UpstreamFeatureSmokeTest::runCustomSleepImages();
  if (!std::getenv("ORBITINK_SIMULATOR_SMOKE_UPSTREAM_FEATURES")) return false;
  UpstreamFeatureSmokeTest::run();
  return true;
}
#endif
