"""One mDNS version for the rebuilt ESP-IDF libraries (custom_sdkconfig).

The Arduino core asks for espressif/mdns with an open range, so a rebuild would take whatever the
registry serves that day. This asks for the version PioArduino built and tested the core with.
"""

import re
from pathlib import Path

Import("env")

platform = env.PioPlatform()
libs = Path(platform.get_package_dir("framework-arduinoespressif32-libs")) / env.BoardConfig().get("build.mcu")
manifest = Path(platform.get_package_dir("framework-arduinoespressif32")) / "idf_component.yml"
shipped = re.search(r"^espressif__mdns: (\S+)$", (libs / "versions.txt").read_text(), re.M)
text = manifest.read_text()
declared = re.search(r"^  espressif/mdns:\n(?:    .*\n)*?    version: (.*)$", text, re.M)
if not shipped or not declared:
    raise SystemExit("pin_mdns.py: mDNS version not found, check the Arduino core's idf_component.yml")
pinned = f"{text[:declared.start(1)]}{shipped[1]}{text[declared.end(1):]}"
if pinned != text:
    manifest.write_text(pinned)
