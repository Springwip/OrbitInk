#!/usr/bin/env python3
"""Old theme choices in settings files, read by the real CrossPointSettings code (beta.3 THM-t).

OrbitInk has one theme and saves none (n° 4). This compiles the uiTheme blocks of
CrossPointSettings::fromJson() and loadFromBinaryFile() as they stand in the source,
with the header's theme values, and checks what each stored value does:
- JSON: Minimal (5) without a file browser choice gives two-line rows; other values do
  not; a retired theme value asks for the cache cleanup; any stored value asks for a
  resave (so the field leaves the file).
- Binary: the theme byte is read whatever it holds and the next field stays aligned;
  a retired value asks for the cleanup.
And no writer puts "uiTheme" back into the file.
"""
import argparse
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]


def block_from(source, marker):
    """The marker's line through the end of the brace block that follows it."""
    start = source.rindex('\n', 0, source.index(marker)) + 1
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def harness():
    settings = (ROOT / 'src/CrossPointSettings.cpp').read_text()
    header = (ROOT / 'src/CrossPointSettings.h').read_text()
    theme_enum = re.search(r'enum UI_THEME\s*\{.*?\};', header, re.S).group()
    retired = re.search(r'static constexpr bool isRetiredUiTheme\(.*?\n  \}', header, re.S).group()
    browser_enum = re.search(r'enum FILE_BROWSER_DISPLAY\s*\{.*?\};', header, re.S).group()
    clamp = re.search(r'auto clamp = \[\]\(.*?\};', settings, re.S).group()

    json_start = settings.index('  // OrbitInk is the only theme: any stored "uiTheme"')
    json_theme = settings[json_start:settings.index('  if (doc["fileBrowserDisplay"].isNull())', json_start)]
    json_browser = block_from(settings, '  if (doc["fileBrowserDisplay"].isNull())')
    # The binary read sits in its own brace block, opened on the line above its comment.
    binary_open = settings.rindex('{', 0, settings.index('// Older builds wrote uiTheme via raw readPod'))
    binary_end, depth = binary_open + 1, 1
    while depth:
        depth += (settings[binary_end] == '{') - (settings[binary_end] == '}')
        binary_end += 1
    binary_theme = settings[binary_open:binary_end]

    # Only fromJson may name the field: nothing writes a theme back.
    writers = [m.start() for m in re.finditer(r'"uiTheme"', settings)
               if not json_start <= m.start() < json_start + len(json_theme)]
    assert not writers, f'"uiTheme" outside the fromJson read at offsets {writers}'

    return f'''
#include <ArduinoJson.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#define LOG_INF(...) ((void)0)
struct File {{ const uint8_t* p; }};
namespace serialization {{
template <typename T> void readPod(File& f, T& v) {{ std::memcpy(&v, f.p, sizeof(v)); f.p += sizeof(v); }}
}}
bool retiredThemeCleanupPending = false;
struct S {{
  {theme_enum}
  {retired}
  {browser_enum}
  uint8_t fileBrowserDisplay = FILE_BROWSER_DISPLAY_1_LINE;
  bool json(JsonVariantConst doc) {{
    bool needsResave = false;
    {clamp}
    (void)clamp;
{json_theme}
{json_browser}
    return needsResave;
  }}
  uint8_t binary(const uint8_t* bytes) {{
    File inputFile{{bytes}};
    {binary_theme}
    uint8_t next = 0;
    serialization::readPod(inputFile, next);
    return next;
  }}
}};
int main(int argc, char** argv) {{
  S s;
  if (argv[1][0] == 'j') {{
    JsonDocument doc;
    deserializeJson(doc, argv[2]);
    const bool resave = s.json(doc.as<JsonVariantConst>());
    std::printf("%u %d %d\\n", s.fileBrowserDisplay, resave, retiredThemeCleanupPending);
  }} else {{
    const uint8_t bytes[] = {{static_cast<uint8_t>(std::atoi(argv[2])), 0xA5}};
    const unsigned next = s.binary(bytes);
    std::printf("%u %d\\n", next, retiredThemeCleanupPending);
  }}
  return 0;
}}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cxx', required=True)
    parser.add_argument('--arduinojson', required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / 'theme.cpp'
        program = Path(tmp) / 'theme'
        source.write_text(harness())
        subprocess.run([args.cxx, '-std=c++17', '-I', args.arduinojson, str(source), '-o', str(program)], check=True)

        def run(*argv):
            return subprocess.run([str(program), *argv], check=True, capture_output=True, text=True).stdout.split()

        retired = {2, 3, 4, 6, 7}
        for value in range(0, 256):
            rows, resave, cleanup = run('j', f'{{"uiTheme":{value}}}')
            assert rows == ('1' if value == 5 else '0'), f'JSON theme {value}: file rows {rows}'
            assert resave == '1', f'JSON theme {value} would stay in the file'
            assert cleanup == ('1' if value in retired else '0'), f'JSON theme {value}: cleanup {cleanup}'
            next_field, cleanup = run('b', str(value))
            assert next_field == str(0xA5), f'binary theme {value} misaligned the next field'
            assert cleanup == ('1' if value in retired else '0'), f'binary theme {value}: cleanup {cleanup}'
        # A file browser choice already saved wins over the Minimal default.
        assert run('j', '{"uiTheme":5,"fileBrowserDisplay":0}')[0] == '0'
        assert run('j', '{"uiTheme":5,"fileBrowserPreview":0}')[0] == '0'
        # No stored theme: nothing to migrate, nothing to resave.
        assert run('j', '{}') == ['0', '0', '0']
    print('Old theme values: Minimal two-line rows, retired caches, binary alignment, no writer')


if __name__ == '__main__':
    main()
