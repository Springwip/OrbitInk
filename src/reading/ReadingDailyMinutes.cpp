#include "ReadingDailyMinutes.h"

#include <Logging.h>
#include <Memory.h>
#include <StoragePaths.h>

#include <algorithm>
#include <cstring>

namespace ReadingDailyMinutes {
namespace {
constexpr char PATH[] = ORBITINK_DATA_DIR "/daily_minutes.bin";
constexpr uint8_t MAGIC[4] = {'B', 'O', 'D', 'M'};
constexpr uint8_t VERSION = 1;
constexpr size_t DOUBTED_DAY_OFFSET = 5;
constexpr size_t LAST_DAY_OFFSET = 8;
constexpr size_t BUCKETS_OFFSET = 12;
// Magic, version, doubted day on 3 bytes, lastDay, seconds per time of day.
constexpr size_t HEADER_SIZE = BUCKETS_OFFSET + READING_TIME_BUCKET_COUNT * sizeof(uint32_t);
constexpr size_t SLOT_SIZE = 2;
// The day totals, then the pending times.
constexpr size_t PENDING_OFFSET = HEADER_SIZE + DAYS * SLOT_SIZE;
constexpr size_t FILE_SIZE = PENDING_OFFSET + DAYS * SLOT_SIZE;
// Slots count tens of seconds: a uint16_t still holds more than a day, and a short
// session is not rounded away the way it would be in whole minutes.
constexpr uint32_t SECONDS_PER_UNIT = 10;

// A day further than this from the last one would empty most of the year: the clock has to
// show such a date on two different days, at most MAX_CONFIRMATION_DAYS apart, first.
constexpr uint32_t MAX_DAYS_FORWARD = DAYS / 2;
constexpr uint32_t MAX_CONFIRMATION_DAYS = 31;
// 2024-01-01, counted from 2000-01-01: an earlier date comes from a clock that lost its time.
constexpr uint32_t FIRST_PLAUSIBLE_DAY = 8766;

enum class Column : uint8_t { Total, Pending };
enum class HeaderRead : uint8_t { Ok, Damaged, Error };

size_t slotOffset(const uint32_t dayIndex, const Column column = Column::Total) {
  return (column == Column::Total ? HEADER_SIZE : PENDING_OFFSET) + (dayIndex % DAYS) * SLOT_SIZE;
}

HeaderRead readHeader(HalFile& file, uint32_t& lastDay, std::array<uint32_t, READING_TIME_BUCKET_COUNT>& buckets) {
  if (file.size() != FILE_SIZE) return HeaderRead::Damaged;
  uint8_t header[HEADER_SIZE];
  if (!file.seekSet(0) || file.read(header, HEADER_SIZE) != static_cast<int>(HEADER_SIZE)) return HeaderRead::Error;
  if (memcmp(header, MAGIC, sizeof(MAGIC)) != 0 || header[4] != VERSION) return HeaderRead::Damaged;
  memcpy(&lastDay, header + LAST_DAY_OFFSET, sizeof(lastDay));
  memcpy(buckets.data(), header + BUCKETS_OFFSET, READING_TIME_BUCKET_COUNT * sizeof(uint32_t));
  return HeaderRead::Ok;
}

bool writeBuckets(HalFile& file, const std::array<uint32_t, READING_TIME_BUCKET_COUNT>& buckets) {
  constexpr size_t size = READING_TIME_BUCKET_COUNT * sizeof(uint32_t);
  return file.seekSet(BUCKETS_OFFSET) && file.write(reinterpret_cast<const uint8_t*>(buckets.data()), size) == size;
}

bool writeLastDay(HalFile& file, const uint32_t lastDay) {
  return file.seekSet(LAST_DAY_OFFSET) &&
         file.write(reinterpret_cast<const uint8_t*>(&lastDay), sizeof(lastDay)) == sizeof(lastDay);
}

bool writeSlot(HalFile& file, const uint32_t dayIndex, const uint16_t units, const Column column = Column::Total) {
  return file.seekSet(slotOffset(dayIndex, column)) &&
         file.write(reinterpret_cast<const uint8_t*>(&units), SLOT_SIZE) == SLOT_SIZE;
}

bool readSlot(HalFile& file, const uint32_t dayIndex, uint16_t& units, const Column column = Column::Total) {
  return file.seekSet(slotOffset(dayIndex, column)) &&
         file.read(reinterpret_cast<uint8_t*>(&units), SLOT_SIZE) == static_cast<int>(SLOT_SIZE);
}

bool addToSlot(HalFile& file, const uint32_t dayIndex, const uint32_t seconds, const Column column) {
  uint16_t units = 0;
  if (!readSlot(file, dayIndex, units, column)) return false;
  const uint32_t total = units + seconds / SECONDS_PER_UNIT;
  return writeSlot(file, dayIndex, total > UINT16_MAX ? UINT16_MAX : static_cast<uint16_t>(total), column);
}

bool inWindow(const uint32_t lastDay, const uint32_t dayIndex) {
  return dayIndex <= lastDay && lastDay - dayIndex < DAYS;
}

// Whether the window may move to dayIndex. A clock that lost its time, or went far off, must
// not cost the year recorded so far.
bool acceptsDay(HalFile& file, const uint32_t lastDay, const uint32_t dayIndex) {
  if (lastDay < FIRST_PLAUSIBLE_DAY) return true;
  if (dayIndex < FIRST_PLAUSIBLE_DAY) return false;
  const bool near = dayIndex <= lastDay ? lastDay - dayIndex < DAYS : dayIndex - lastDay <= MAX_DAYS_FORWARD;
  if (near) return true;
  uint8_t stored[3] = {};
  if (!file.seekSet(DOUBTED_DAY_OFFSET) || file.read(stored, sizeof(stored)) != static_cast<int>(sizeof(stored))) {
    return false;
  }
  const uint32_t doubted = stored[0] | (stored[1] << 8) | (stored[2] << 16);
  if (doubted != 0 && dayIndex > doubted && dayIndex - doubted <= MAX_CONFIRMATION_DAYS) return true;
  if (dayIndex == doubted) return false;
  LOG_ERR("DMIN", "Day %u is far from day %u: waiting for another day to confirm it", static_cast<unsigned>(dayIndex),
          static_cast<unsigned>(lastDay));
  const uint8_t doubt[3] = {static_cast<uint8_t>(dayIndex), static_cast<uint8_t>(dayIndex >> 8),
                            static_cast<uint8_t>(dayIndex >> 16)};
  if (!file.seekSet(DOUBTED_DAY_OFFSET) || file.write(doubt, sizeof(doubt)) != sizeof(doubt)) {
    LOG_ERR("DMIN", "Cannot update %s", PATH);
  }
  return false;
}

// replace: a damaged file is there. Without it, a file the card failed to show is left alone.
bool createFile(HalFile& file, const uint32_t lastDay, const bool replace) {
  file = Storage.open(PATH, O_RDWR | O_CREAT | (replace ? O_TRUNC : O_EXCL));
  if (!file) {
    LOG_ERR("DMIN", "Cannot create %s", PATH);
    return false;
  }
  uint8_t header[HEADER_SIZE] = {};
  memcpy(header, MAGIC, sizeof(MAGIC));
  header[4] = VERSION;
  memcpy(header + LAST_DAY_OFFSET, &lastDay, sizeof(lastDay));
  if (file.write(header, HEADER_SIZE) != HEADER_SIZE) return false;
  constexpr uint16_t empty = 0;
  for (size_t i = 0; i < 2 * DAYS; i++) {
    if (file.write(reinterpret_cast<const uint8_t*>(&empty), SLOT_SIZE) != SLOT_SIZE) return false;
  }
  return true;
}

// Moves the window so it ends on dayIndex, clearing the days it uncovers. A clock that
// went back past the whole window (a bad date corrected) would otherwise leave every
// later day out of it until the bad date came around again.
bool advanceWindow(HalFile& file, uint32_t& lastDay, const uint32_t dayIndex) {
  const bool jumpedBack = lastDay >= dayIndex + DAYS;
  if (dayIndex <= lastDay && !jumpedBack) return true;
  // A clock chip that lost its time goes back to 2000-01-01, day 0: the window then
  // starts there, and the slots of the days before it are cleared as they come in.
  const uint32_t windowStart = dayIndex + 1 >= DAYS ? dayIndex + 1 - DAYS : 0;
  const uint32_t first = !jumpedBack && dayIndex - lastDay < DAYS ? lastDay + 1 : windowStart;
  for (uint32_t day = first; day <= dayIndex; day++) {
    if (!writeSlot(file, day, 0) || !writeSlot(file, day, 0, Column::Pending)) return false;
  }
  lastDay = dayIndex;
  return writeLastDay(file, lastDay);
}

void subtractSeconds(ReadingStatsDateTime& dateTime, const uint32_t seconds) {
  const uint32_t intoDay = dateTime.hour * 3600u + dateTime.minute * 60u + dateTime.second;
  uint32_t remainder = 0;
  if (seconds <= intoDay) {
    remainder = intoDay - seconds;
  } else {
    const uint32_t deficit = seconds - intoDay;
    const uint32_t days = (deficit + 86399u) / 86400u;
    addDaysToReadingStatsDate(dateTime.date, -static_cast<int>(days));
    remainder = days * 86400u - deficit;
  }
  dateTime.hour = static_cast<uint8_t>(remainder / 3600u);
  dateTime.minute = static_cast<uint8_t>(remainder % 3600u / 60u);
  dateTime.second = static_cast<uint8_t>(remainder % 60u);
}

// Opens the file to record on `day`, creating it when there is none or a damaged one. False
// when the card could not read it: the year it holds must not be replaced by an empty one.
bool openToRecord(HalFile& file, const uint32_t day, uint32_t& lastDay,
                  std::array<uint32_t, READING_TIME_BUCKET_COUNT>& buckets) {
  file = Storage.open(PATH, O_RDWR);
  const bool present = static_cast<bool>(file);
  if (present) {
    const HeaderRead header = readHeader(file, lastDay, buckets);
    if (header == HeaderRead::Ok) return true;
    file.close();
    if (header == HeaderRead::Error) {
      LOG_ERR("DMIN", "Cannot read %s: left as it is", PATH);
      return false;
    }
  }
  lastDay = day;
  buckets.fill(0);
  if (createFile(file, day, present)) return true;
  if (file) {
    file.close();
    Storage.remove(PATH);
  }
  return false;
}

bool addToDay(HalFile& file, uint32_t& lastDay, const uint32_t dayIndex, const uint32_t seconds) {
  return advanceWindow(file, lastDay, dayIndex) && addToSlot(file, dayIndex, seconds, Column::Total) &&
         addToSlot(file, dayIndex, seconds, Column::Pending);
}
}  // namespace

void record(const ReadingStatsDateTime* localStart, const uint32_t seconds) {
  if (seconds == 0) return;

  ReadingStatsDateTime cursor;
  if (localStart != nullptr) {
    cursor = *localStart;
  } else {
    if (!getCurrentLocalReadingStatsDateTimeAnyClock(cursor)) return;
    subtractSeconds(cursor, seconds);  // the span just ended
  }
  if (!cursor.isValid()) return;

  const uint32_t firstDay = readingStatsDayIndex(cursor.date);
  uint32_t lastDay = firstDay;
  std::array<uint32_t, READING_TIME_BUCKET_COUNT> buckets{};
  HalFile file;
  if (!openToRecord(file, firstDay, lastDay, buckets)) return;
  if (!acceptsDay(file, lastDay, firstDay)) {
    file.close();
    return;
  }

  uint32_t remaining = seconds;
  uint32_t done = 0;
  while (remaining > 0) {
    // One hour at a time: a segment stays on one day and in one time bucket.
    const uint32_t secondsUntilNextHour = 3600u - (cursor.minute * 60u + cursor.second);
    const uint32_t segment = remaining < secondsUntilNextHour ? remaining : secondsUntilNextHour;
    // The day slots count 10 s units: a segment gets the units the span has reached by its
    // end, less those before it, so the seconds an hour boundary splits are not lost twice
    // (35 s + 85 s used to count 3 + 8 units, 110 s, for 120 s read).
    const uint32_t slotSeconds =
        (done + segment) / SECONDS_PER_UNIT * SECONDS_PER_UNIT - done / SECONDS_PER_UNIT * SECONDS_PER_UNIT;
    done += segment;
    if (!addToDay(file, lastDay, readingStatsDayIndex(cursor.date), slotSeconds)) {
      LOG_ERR("DMIN", "Cannot update %s", PATH);
      break;
    }
    buckets[static_cast<size_t>(readingTimeBucketForHour(cursor.hour))] += segment;
    remaining -= segment;
    addSecondsToReadingStatsDateTime(cursor, segment);
  }
  if (!writeBuckets(file, buckets)) LOG_ERR("DMIN", "Cannot update %s", PATH);
  file.close();
}

bool reset() { return !Storage.exists(PATH) || Storage.remove(PATH); }

Reader::Reader() : file(Storage.open(PATH, O_RDONLY)) {
  valid = file && readHeader(file, lastDay, buckets) == HeaderRead::Ok;
  if (!valid) return;
  // The two columns sit back to back right after the header (readHeader left the file there).
  constexpr size_t bytes = 2 * DAYS * SLOT_SIZE;
  slots = makeUniqueNoThrow<uint16_t[]>(2 * DAYS);
  if (slots && file.read(reinterpret_cast<uint8_t*>(slots.get()), bytes) == static_cast<int>(bytes)) {
    file.close();
    return;
  }
  slots.reset();  // keep reading in place
}

Reader::~Reader() {
  if (file) file.close();
}

uint16_t Reader::slot(const uint32_t dayIndex, const bool pending) {
  if (!valid || !inWindow(lastDay, dayIndex)) return 0;
  uint16_t units = 0;
  if (slots) {
    units = slots[(pending ? DAYS : 0) + dayIndex % DAYS];
  } else if (!readSlot(file, dayIndex, units, pending ? Column::Pending : Column::Total)) {
    return 0;
  }
  return static_cast<uint16_t>(units * SECONDS_PER_UNIT / 60);
}

uint16_t Reader::minutes(const uint32_t dayIndex) { return slot(dayIndex, false); }

uint16_t Reader::pendingMinutes(const uint32_t dayIndex) { return slot(dayIndex, true); }

PendingRebuild::PendingRebuild() : file(Storage.open(PATH, O_RDWR)) {
  std::array<uint32_t, READING_TIME_BUCKET_COUNT> buckets{};
  valid = file && readHeader(file, lastDay, buckets) == HeaderRead::Ok;
  static constexpr uint8_t zeros[64] = {};
  for (size_t done = 0; valid && done < DAYS * SLOT_SIZE; done += sizeof(zeros)) {
    const size_t chunk = std::min(sizeof(zeros), DAYS * SLOT_SIZE - done);
    valid = file.seekSet(PENDING_OFFSET + done) && file.write(zeros, chunk) == chunk;
  }
  if (file && !valid) LOG_ERR("DMIN", "Cannot reset the pending time in %s", PATH);
}

PendingRebuild::~PendingRebuild() {
  if (file) file.close();
}

void PendingRebuild::add(const uint32_t dayIndex, const uint32_t seconds) {
  if (!valid || seconds == 0 || !inWindow(lastDay, dayIndex)) return;
  if (!addToSlot(file, dayIndex, seconds, Column::Pending)) LOG_ERR("DMIN", "Cannot update %s", PATH);
}

void recordSession(const uint32_t seconds) {
  if (seconds < 10) return;
  // Also runs on boards without a clock chip, on the system clock set over Wi-Fi.
  record(nullptr, seconds);
}

}  // namespace ReadingDailyMinutes
