// Prints "<active code>|<right to left>|<settings title>" after I18N.begin(argv[1]).
#include <I18n.h>
#include <I18nStrings.h>

#include <cstdio>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  I18N.begin(argv[1]);
  std::printf("%s|%d|%s\n", I18N.getCode(), I18N.isRightToLeft() ? 1 : 0, tr(STR_SETTINGS_TITLE));
  return 0;
}
