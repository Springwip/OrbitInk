// One printf engine and one scanf engine instead of five (P9, flash study of 12/12/2026).
//
// newlib links a separate formatting engine for each family of callers:
//  - _svfprintf_r  (strings, floats)   snprintf/vsnprintf everywhere: kept;
//  - _svfiprintf_r (strings, integers) sniprintf, pulled by strftime;
//  - _vfprintf_r   (FILE*, floats)     printf/fprintf/vprintf (IDF logs, expat, heap_caps);
//  - __ssvfiscanf_r (integers)         siscanf, pulled by tzset: kept;
//  - __ssvfscanf_r  (floats)           sscanf; no caller in the firmware reads a float.
// The wrappers below (enabled by -Wl,--wrap in platformio.ini) send the three others to the
// two kept engines, so their code is no longer linked (about 33 KB on the EEGO A4).
//
// Behaviour: integer formats print the same through the float-capable engine; every sscanf
// in src/, lib/ and the SDK uses integer and string conversions only (%d %u %x %s %lld %lu
// %n). FILE* output is formatted into a 128-byte stack buffer (an exact heap buffer beyond)
// and written with fwrite. A format that cannot be allocated is dropped, never truncated.
#include <reent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

int _svfprintf_r(struct _reent* reent, FILE* fp, const char* format, va_list args);
int __ssvfiscanf_r(struct _reent* reent, FILE* fp, const char* format, va_list args);

int __wrap__svfiprintf_r(struct _reent* reent, FILE* fp, const char* format, va_list args) {
  return _svfprintf_r(reent, fp, format, args);
}

int __wrap___ssvfscanf_r(struct _reent* reent, FILE* fp, const char* format, va_list args) {
  return __ssvfiscanf_r(reent, fp, format, args);
}

static int formatToFile(FILE* fp, const char* format, va_list args) {
  char small[128];
  va_list copy;
  va_copy(copy, args);
  const int length = vsnprintf(small, sizeof(small), format, copy);
  va_end(copy);
  if (length < 0) return length;
  if ((size_t)length < sizeof(small)) return (int)fwrite(small, 1, (size_t)length, fp);
  // Longer than the stack buffer: an exact heap buffer, released before returning.
  char* large = (char*)malloc((size_t)length + 1);
  if (!large) return -1;
  vsnprintf(large, (size_t)length + 1, format, args);
  const int written = (int)fwrite(large, 1, (size_t)length, fp);
  free(large);
  return written;
}

int __wrap__vfprintf_r(struct _reent* reent, FILE* fp, const char* format, va_list args) {
  (void)reent;
  return formatToFile(fp, format, args);
}

int __wrap_vfprintf(FILE* fp, const char* format, va_list args) { return formatToFile(fp, format, args); }
