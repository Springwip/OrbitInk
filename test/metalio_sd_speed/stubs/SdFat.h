#pragma once
#include <cstddef>
#include <cstdint>
using Sector_t = uint32_t;
class FsBlockDeviceInterface {
 public:
  virtual ~FsBlockDeviceInterface() = default;
  virtual void end() = 0;
  virtual bool isBusy() = 0;
  virtual bool readSector(Sector_t, uint8_t*) = 0;
  virtual bool readSectors(Sector_t, uint8_t*, size_t) = 0;
  virtual bool writeSector(Sector_t, const uint8_t*) = 0;
  virtual bool writeSectors(Sector_t, const uint8_t*, size_t) = 0;
  virtual Sector_t sectorCount() = 0;
  virtual bool syncDevice() = 0;
};
