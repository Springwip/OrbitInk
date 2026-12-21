#pragma once

#include <Logging.h>
#include <mbedtls/sha256.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>

#include "FirmwareBoardTag.h"

// The checks every firmware image goes through, apart from the flash and SD hardware so a
// native test drives them (test/firmware_image_check): the bootloader's own checks on a file
// before it is written (validateImage), and the same checks on the image read back from the
// slot before the boot selection changes (verifyWrittenImage, Newt audit n° 3). Any byte
// source with read(), seek() and fileSize() works: an SD file, an OTA slot, a test buffer.

namespace firmware_flash {

enum class Result {
  OK,
  OPEN_FAIL,
  TOO_SMALL,
  TOO_LARGE,
  BAD_MAGIC,
  BAD_SEGMENTS,  // segment table malformed or runs past EOF
  BAD_CHECKSUM,  // ESP image XOR checksum mismatch
  BAD_SHA,       // SHA256 trailer mismatch (hash_appended images)
  BAD_CHIP,      // image chip_id doesn't match the running MCU family
  WRONG_BOARD,   // image carries a board tag naming a different board
  BAD_SIZE,      // body+pad+sha length doesn't match file size
  NO_PARTITION,
  OOM,
  READ_FAIL,
  ERASE_FAIL,
  WRITE_FAIL,
  OTADATA_FAIL,
  DATA_LAYOUT_FAIL,  // an older image needs the old data layout, which could not be restored
  VERIFY_FAIL,       // the image read back from the slot is not the image validated before writing
};

inline const char* resultName(const Result r) {
  switch (r) {
    case Result::OK:
      return "OK";
    case Result::OPEN_FAIL:
      return "OPEN_FAIL";
    case Result::TOO_SMALL:
      return "TOO_SMALL";
    case Result::TOO_LARGE:
      return "TOO_LARGE";
    case Result::BAD_MAGIC:
      return "BAD_MAGIC";
    case Result::BAD_SEGMENTS:
      return "BAD_SEGMENTS";
    case Result::BAD_CHECKSUM:
      return "BAD_CHECKSUM";
    case Result::BAD_SHA:
      return "BAD_SHA";
    case Result::BAD_CHIP:
      return "BAD_CHIP";
    case Result::WRONG_BOARD:
      return "WRONG_BOARD";
    case Result::BAD_SIZE:
      return "BAD_SIZE";
    case Result::NO_PARTITION:
      return "NO_PARTITION";
    case Result::OOM:
      return "OOM";
    case Result::READ_FAIL:
      return "READ_FAIL";
    case Result::ERASE_FAIL:
      return "ERASE_FAIL";
    case Result::WRITE_FAIL:
      return "WRITE_FAIL";
    case Result::OTADATA_FAIL:
      return "OTADATA_FAIL";
    case Result::DATA_LAYOUT_FAIL:
      return "DATA_LAYOUT_FAIL";
    case Result::VERIFY_FAIL:
      return "VERIFY_FAIL";
  }
  return "?";
}

inline constexpr uint8_t ESP_IMAGE_MAGIC = 0xE9;
inline constexpr size_t MIN_FIRMWARE_SIZE = 64 * 1024;
inline constexpr size_t CHUNK = 4096;
inline constexpr size_t SHA_TRAILER = 32;
inline constexpr uint8_t CHECKSUM_SEED = 0xEF;
inline constexpr size_t HEADER_SIZE = 24;
inline constexpr size_t SEG_HEADER_SIZE = 8;

// What validateImage() accepted: the image length and the SHA-256 of every byte before the
// trailer. A written image is the validated one only when both match.
struct ImageDigest {
  size_t length = 0;
  uint8_t sha256[SHA_TRAILER] = {};
};

// Stream `length` bytes from `file` starting at the current read offset, feeding them through
// both the XOR-checksum and SHA256 accumulators. Used by validateImageFile so the whole image
// is verified end-to-end without holding it in RAM (ESP32-C3 only has ~380 KB).
template <class Source>
Result feedHashAndChecksum(Source& file, size_t length, uint8_t* xorAccum, mbedtls_sha256_context* sha, uint8_t* buf,
                           board_tag::Scanner* tagScanner) {
  size_t remaining = length;
  while (remaining > 0) {
    const size_t want = std::min<size_t>(CHUNK, remaining);
    const int got = file.read(buf, want);
    if (got <= 0 || static_cast<size_t>(got) != want) return Result::READ_FAIL;
    if (sha) mbedtls_sha256_update(sha, buf, want);
    if (tagScanner) tagScanner->feed(buf, want);
    if (xorAccum) {
      uint8_t acc = *xorAccum;
      for (size_t i = 0; i < want; i++) acc ^= buf[i];
      *xorAccum = acc;
    }
    remaining -= want;
  }
  return Result::OK;
}

// The bootloader's checks over any byte source with read(), seek() and fileSize(): an SD
// file about to be flashed, or an OTA slot about to be booted again (PartitionSource).
template <class Source>
Result validateImage(Source& file, size_t partitionSize, const uint16_t runningChipId, ImageDigest* digest = nullptr) {
  if (!file.seek(0)) {
    LOG_ERR("FLASH", "validate: seek failed");
    return Result::READ_FAIL;
  }
  const size_t fileSize = file.fileSize();
  if (fileSize < MIN_FIRMWARE_SIZE) {
    LOG_ERR("FLASH", "validate: too small: %u", static_cast<unsigned>(fileSize));
    return Result::TOO_SMALL;
  }
  if (partitionSize > 0 && fileSize > partitionSize) {
    LOG_ERR("FLASH", "validate: too large: %u > %u", static_cast<unsigned>(fileSize),
            static_cast<unsigned>(partitionSize));
    return Result::TOO_LARGE;
  }

  uint8_t header[HEADER_SIZE];
  if (file.read(header, HEADER_SIZE) != static_cast<int>(HEADER_SIZE)) {
    LOG_ERR("FLASH", "validate: header read failed");
    return Result::READ_FAIL;
  }
  if (header[0] != ESP_IMAGE_MAGIC) {
    LOG_ERR("FLASH", "validate: bad magic 0x%02X", header[0]);
    return Result::BAD_MAGIC;
  }
  uint16_t imageChipId;
  std::memcpy(&imageChipId, header + 12, sizeof(imageChipId));
  if (runningChipId != 0xFFFF && imageChipId != runningChipId) {
    LOG_ERR("FLASH", "validate: wrong chip: image=0x%04X device=0x%04X", imageChipId, runningChipId);
    return Result::BAD_CHIP;
  }
  const uint8_t segCount = header[1];
  const bool hashAppended = header[23] != 0;

  auto buf = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[CHUNK]);
  if (!buf) {
    return Result::OOM;
  }

  mbedtls_sha256_context shaCtx;
  mbedtls_sha256_init(&shaCtx);
  mbedtls_sha256_starts(&shaCtx, /*is224=*/0);
  mbedtls_sha256_update(&shaCtx, header, HEADER_SIZE);

  uint8_t xorAccum = CHECKSUM_SEED;
  size_t pos = HEADER_SIZE;
  // Scan the segment stream already read for integrity validation, avoiding
  // additional SD I/O or a whole-image buffer on memory-constrained X3/X4.
  board_tag::Scanner tagScanner;

  for (uint8_t i = 0; i < segCount; i++) {
    if (pos + SEG_HEADER_SIZE > fileSize) {
      LOG_ERR("FLASH", "validate: seg %u header overruns EOF at %u", i, static_cast<unsigned>(pos));
      mbedtls_sha256_free(&shaCtx);
      return Result::BAD_SEGMENTS;
    }
    uint8_t segHdr[SEG_HEADER_SIZE];
    if (file.read(segHdr, SEG_HEADER_SIZE) != static_cast<int>(SEG_HEADER_SIZE)) {
      mbedtls_sha256_free(&shaCtx);
      return Result::READ_FAIL;
    }
    mbedtls_sha256_update(&shaCtx, segHdr, SEG_HEADER_SIZE);
    pos += SEG_HEADER_SIZE;

    uint32_t dataLen;
    std::memcpy(&dataLen, segHdr + 4, sizeof(dataLen));
    if (pos + dataLen > fileSize) {
      LOG_ERR("FLASH", "validate: seg %u data overruns EOF (%u + %u > %u)", i, static_cast<unsigned>(pos),
              static_cast<unsigned>(dataLen), static_cast<unsigned>(fileSize));
      mbedtls_sha256_free(&shaCtx);
      return Result::BAD_SEGMENTS;
    }

    const Result feedRes = feedHashAndChecksum(file, dataLen, &xorAccum, &shaCtx, buf.get(), &tagScanner);
    if (feedRes != Result::OK) {
      mbedtls_sha256_free(&shaCtx);
      return feedRes;
    }
    pos += dataLen;
  }

  if (tagScanner.mismatch()) {
    LOG_ERR("FLASH", "validate: wrong board: image=%s device=%.*s", tagScanner.foundName(),
            static_cast<int>(board_tag::boardNameLen()), board_tag::boardName());
    mbedtls_sha256_free(&shaCtx);
    return Result::WRONG_BOARD;
  }

  // pad_end is the 16-byte aligned offset at which the checksum byte sits at pad_end - 1.
  const size_t padEnd = (pos + 16) & ~static_cast<size_t>(15);
  const size_t expectedTotal = padEnd + (hashAppended ? SHA_TRAILER : 0);
  if (expectedTotal != fileSize) {
    LOG_ERR("FLASH", "validate: size mismatch body+pad=%u sha=%u expected=%u actual=%u", static_cast<unsigned>(padEnd),
            static_cast<unsigned>(hashAppended ? SHA_TRAILER : 0), static_cast<unsigned>(expectedTotal),
            static_cast<unsigned>(fileSize));
    mbedtls_sha256_free(&shaCtx);
    return Result::BAD_SIZE;
  }

  // Read the padding bytes (which include the stored checksum at the last byte) into the SHA stream.
  const size_t padLen = padEnd - pos;
  uint8_t padBuf[16];
  if (padLen > sizeof(padBuf)) {
    mbedtls_sha256_free(&shaCtx);
    return Result::BAD_SIZE;
  }
  if (padLen > 0 && file.read(padBuf, padLen) != static_cast<int>(padLen)) {
    mbedtls_sha256_free(&shaCtx);
    return Result::READ_FAIL;
  }
  mbedtls_sha256_update(&shaCtx, padBuf, padLen);

  const uint8_t storedChecksum = padBuf[padLen - 1];
  if ((xorAccum & 0xFF) != storedChecksum) {
    LOG_ERR("FLASH", "validate: checksum mismatch computed=0x%02X stored=0x%02X", xorAccum, storedChecksum);
    mbedtls_sha256_free(&shaCtx);
    return Result::BAD_CHECKSUM;
  }

  uint8_t computed[SHA_TRAILER];
  mbedtls_sha256_finish(&shaCtx, computed);
  if (hashAppended) {
    uint8_t stored[SHA_TRAILER];
    if (file.read(stored, SHA_TRAILER) != static_cast<int>(SHA_TRAILER)) {
      mbedtls_sha256_free(&shaCtx);
      return Result::READ_FAIL;
    }
    if (std::memcmp(computed, stored, SHA_TRAILER) != 0) {
      LOG_ERR("FLASH", "validate: SHA256 mismatch");
      mbedtls_sha256_free(&shaCtx);
      return Result::BAD_SHA;
    }
  }

  mbedtls_sha256_free(&shaCtx);
  if (!file.seek(0)) {
    LOG_ERR("FLASH", "validate: rewind failed");
    return Result::READ_FAIL;
  }
  if (digest) {
    // Every byte before the trailer went through `computed`, and the trailer (when there is
    // one) equals it: length and digest name the whole file.
    digest->length = fileSize;
    std::memcpy(digest->sha256, computed, SHA_TRAILER);
  }
  return Result::OK;
}

// Reads back the image just written to a slot and checks it is the image validated before
// writing: the bootloader's checks again (header, segments, checksum, SHA trailer, chip,
// board) and the same length and digest. A write reported as done can still leave other
// bytes in flash, and the second SD read (the write pass) can differ from the validation
// pass. Any failure, a read error included, is VERIFY_FAIL: the caller leaves the boot
// selection and the data folders as they are.
template <class Source>
Result verifyWrittenImage(Source& written, const size_t slotSize, const uint16_t runningChipId,
                          const ImageDigest& expected) {
  if (expected.length == 0) {
    LOG_ERR("FLASH", "verify: no validated image to compare with");
    return Result::VERIFY_FAIL;
  }
  ImageDigest found;
  const Result check = validateImage(written, slotSize, runningChipId, &found);
  if (check != Result::OK) {
    LOG_ERR("FLASH", "verify: written image refused: %s", resultName(check));
    return Result::VERIFY_FAIL;
  }
  if (found.length != expected.length) {
    LOG_ERR("FLASH", "verify: written image is %u bytes, validated %u", static_cast<unsigned>(found.length),
            static_cast<unsigned>(expected.length));
    return Result::VERIFY_FAIL;
  }
  if (std::memcmp(found.sha256, expected.sha256, SHA_TRAILER) != 0) {
    LOG_ERR("FLASH", "verify: written image differs from the validated one");
    return Result::VERIFY_FAIL;
  }
  return Result::OK;
}

}  // namespace firmware_flash
