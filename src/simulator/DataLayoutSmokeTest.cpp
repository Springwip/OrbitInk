#ifdef SIMULATOR
// --storage-migration, REV-t (beta.3 n° 1, lot D): the way back to an older firmware, end to
// end in the running app. CROSSINK_SIMULATOR_SMOKE_DATA_LAYOUT selects the path:
//   usb-flash          Diagnostics > Actions > "prepare an older version (USB flash)", run as
//                      its row runs it; the app then stays up on the final message, so the
//                      test can check that nothing writes a new data folder afterwards.
//   cancelled-install  an image without the layout marker about to become the boot image
//                      (data_folders::prepareForImage(false), as switchBootImage calls it), then
//                      a failed switch (restoreAfterCancelledInstall): the old layout comes and
//                      goes back, both checked on the card here.
// scripts/run_storage_migration_smoke_test.py checks the card itself after each run.
#include "DataLayoutSmokeTest.h"

#include <HalStorage.h>
#include <Logging.h>
#include <StoragePaths.h>

#include <cstdlib>
#include <cstring>
#include <memory>

#include "activities/ActivityManager.h"
#include "activities/settings/DiagnosticsActivity.h"
#include "util/DataFolderMigration.h"

extern ActivityManager activityManager;
extern GfxRenderer renderer;
extern MappedInputManager mappedInputManager;

namespace {
int phase = 0;

[[noreturn]] void fail(const char* what) {
  LOG_ERR("SMOKE", "Simulator smoke test failed: data layout, %s", what);
  std::_Exit(1);
}

bool oldLayoutOnCard() { return Storage.exists(ORBITINK_LEGACY_DATA_DIR) && !Storage.exists(ORBITINK_DATA_DIR); }
bool newLayoutOnCard() { return Storage.exists(ORBITINK_DATA_DIR) && !Storage.exists(ORBITINK_LEGACY_DATA_DIR); }
}  // namespace

bool tickDataLayoutSmokeTest() {
  const char* mode = std::getenv("CROSSINK_SIMULATOR_SMOKE_DATA_LAYOUT");
  if (!mode) return false;
  if (phase == 0) {
    if (!activityManager.isCurrentActivityNamed("Home")) return true;
    phase = 1;
    if (std::strcmp(mode, "usb-flash") == 0) {
      activityManager.replaceActivity(std::make_unique<DiagnosticsActivity>(renderer, mappedInputManager));
    }
    return true;
  }
  if (phase == 1) {
    phase = 2;
    if (std::strcmp(mode, "usb-flash") == 0) {
      auto* diagnostics = dynamic_cast<DiagnosticsActivity*>(activityManager.simulatorCurrentActivity());
      if (!diagnostics) fail("Diagnostics did not open");
      diagnostics->simulatorPrepareOldLayout();
      if (!oldLayoutOnCard()) fail("the Diagnostics action did not restore the old layout");
      LOG_INF("SMOKE", "Data layout smoke: old layout ready for a USB flash");
    } else if (std::strcmp(mode, "cancelled-install") == 0) {
      if (!data_folders::prepareForImage(false)) fail("the old layout was not restored for an older image");
      if (!oldLayoutOnCard()) fail("an older image was about to boot on the new layout");
      data_folders::restoreAfterCancelledInstall();
      if (!newLayoutOnCard()) fail("the data folder did not come back after the cancelled install");
      LOG_INF("SMOKE", "Data layout smoke: old layout restored, then the data folder after a cancelled install");
    } else {
      fail("unknown CROSSINK_SIMULATOR_SMOKE_DATA_LAYOUT");
    }
    return true;
  }
  return true;  // stay up: the test watches what the app writes next
}
#endif
