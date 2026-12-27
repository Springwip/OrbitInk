"""USB Drive with rebuilt ESP-IDF libraries (custom_sdkconfig).

PioArduino keeps its prebuilt TinyUSB library then, but the new sdkconfig.h loses the
CONFIG_TINYUSB_* options: ESP-IDF does not know them, and without them the core leaves its USB
classes out. This header brings them back, from the configuration the library was built with
(kept as sdkconfig.orig). The rebuild itself compiles the core without TinyUSB: hence the guard.
"""

from pathlib import Path

Import("env")

libs = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32-libs")) / env.BoardConfig().get("build.mcu")
prebuilt = libs / "sdkconfig.orig"
if not prebuilt.is_file():  # nothing rebuilt yet
    prebuilt = libs / "sdkconfig"
options = [line.split("=", 1) for line in prebuilt.read_text().splitlines() if line.startswith("CONFIG_TINYUSB_")]
if ["CONFIG_TINYUSB_MSC_ENABLED", "y"] not in options:
    raise SystemExit(f"tinyusb_options.py: no USB mass storage in {prebuilt}")
lines = ["#if __has_include(<tusb.h>) && !defined(CONFIG_TINYUSB_ENABLED)"]
lines += [f"#define {name} {1 if value == 'y' else value}" for name, value in options]
header = Path(env.subst("$BUILD_DIR")) / "tinyusb_options.h"
header.parent.mkdir(parents=True, exist_ok=True)
header.write_text("\n".join(lines + ["#endif", ""]))
env.Append(CCFLAGS=["-include", str(header)])
