// Interface languages come only from the firmware (English and French on OrbitInk).
// A saved code that is not built in (an SD install by an earlier firmware) starts in
// English, and the French built into the firmware still works.
#include <I18n.h>
#include <I18nStrings.h>

#include <cassert>
#include <cstring>
#include <string>

int main(int argc, char** argv) {
  assert(argc == 3);
  I18N.begin(argv[1]);
  assert(std::strcmp(I18N.getCode(), argv[2]) == 0);
  assert(!I18N.isRightToLeft());
  const std::string settings = tr(STR_SETTINGS_TITLE);
  assert(settings == (std::strcmp(argv[2], "FR") == 0 ? "Réglages" : "Settings"));
  return 0;
}
