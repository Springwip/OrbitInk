"""EEGO A4 panel driver: whole sequences and their fault check (Newt audit n° 5).

Exports the pinned FreeInk SDK, applies the A4 build's SDK patches (as
test_sdk_patched_display.py does), and builds test/a4_display_sequence against the A4
driver with the SDK's recording bus, extended with an ordered log of commands and BUSY
waits. Then, like Newt's display tests, it breaks the driver on purpose, one fault at a
time, and requires the sequence test to catch each fault: a check that cannot fail
proves nothing. A fault whose driver line no longer exists fails too, so an SDK update
is re-read here.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_sdk_patched_display import ROOT, SDK, a4_patches  # noqa: E402

SEQUENCE_TEST = ROOT / "test/a4_display_sequence/A4DisplaySequenceTest.cpp"
DRIVER = "libs/display/FreeInkDisplay/src/driver/Uc8279cA4Driver.cpp"
HOST = "libs/display/FreeInkDisplay/test/host"

# The recording bus of run_uc8279c_a4.py, with an ordered event log.
BUS_EDITS = (
    ("  std::vector<uint8_t> commands, lut21, lut22, lut23, lut24;\n",
     "  std::vector<uint8_t> commands, lut21, lut22, lut23, lut24;\n  std::vector<int> events;\n"),
    ("    commands.push_back(c);\n", "    commands.push_back(c);\n    events.push_back(c);\n"),
    ("    ++busyWaits;\n", "    ++busyWaits;\n    events.push_back(0x100);\n"),
)

# One fault each: (what breaks, driver text, replacement).
FAULTS = (
    ("no power-on before a refresh",
     "  if (_screenOn) return;\n  bus.cmd(CMD_POWER_ON);\n", "  if (_screenOn) return;\n"),
    ("refresh not waited out",
     '  if (!refreshDone) bus.waitActiveLow(" A4 refresh", REFRESH_GUARD_MS, REFRESH_TIMEOUT_MS);\n', ""),
    ("deep sleep with the rails on",
     "void Uc8279cA4Driver::deepSleep(EpdBus& bus) {\n  if (_screenOn) {\n    bus.cmd(CMD_POWER_OFF);\n",
     "void Uc8279cA4Driver::deepSleep(EpdBus& bus) {\n  if (_screenOn) {\n"),
    ("no idle power-off",
     "  if (!_screenOn || _basePending || millis() - _lastRefreshMs < IDLE_POWER_OFF_MS) return;\n"
     "  bus.cmd(CMD_POWER_OFF);\n",
     "  if (!_screenOn || _basePending || millis() - _lastRefreshMs < IDLE_POWER_OFF_MS) return;\n"),
    ("four-gray refresh before its waveform",
     "  loadGrayLut(bus);\n  ensurePowerOn(bus);\n  bus.cmd(CMD_DISPLAY_REFRESH);\n",
     "  ensurePowerOn(bus);\n  bus.cmd(CMD_DISPLAY_REFRESH);\n  loadGrayLut(bus);\n"),
    ("VCOM left out of the controller init",
     "  bus.cmdData(CMD_VCOM_DC, &_vcom, 1);\n  bus.cmdData(CMD_PLL_CONTROL, &pll, 1);\n",
     "  bus.cmdData(CMD_PLL_CONTROL, &pll, 1);\n"),
    ("old plane not re-seeded after a four-gray screen",
     "  fillControllerRam(bus, CMD_DTM1, 0xff);\n  bus.cmd(CMD_POWER_OFF);\n", "  bus.cmd(CMD_POWER_OFF);\n"),
    ("four-gray pre-clear not waited out",
     "  fillControllerRam(bus, CMD_DTM2, 0x00);\n  bus.cmd(CMD_DISPLAY_REFRESH);\n"
     '  bus.waitActiveLow(" A4 refresh", REFRESH_GUARD_MS, REFRESH_TIMEOUT_MS);\n',
     "  fillControllerRam(bus, CMD_DTM2, 0x00);\n  bus.cmd(CMD_DISPLAY_REFRESH);\n"),
    ("power-off before reset not waited out",
     '  if (_screenOn) {\n    bus.cmd(CMD_POWER_OFF);\n    bus.waitActiveLow(" A4 power-off", POWER_GUARD_MS, POWER_TIMEOUT_MS);\n'
     "    _screenOn = false;\n  }\n  // EpdBus's generic",
     "  if (_screenOn) {\n    bus.cmd(CMD_POWER_OFF);\n    _screenOn = false;\n  }\n  // EpdBus's generic"),
)


def replace_once(text, old, new, where):
    count = text.count(old)
    if count != 1:
        raise SystemExit(f"{where}: expected one match, found {count}:\n{old}")
    return text.replace(old, new)


def prepare(tree):
    archive = subprocess.run(["git", "-C", str(SDK), "archive", "HEAD"], check=True, capture_output=True).stdout
    subprocess.run(["tar", "-x", "-C", str(tree)], input=archive, check=True)
    for name in a4_patches():
        subprocess.run(["git", "apply", "--directory=", str(ROOT / "patches/freeink-sdk" / name)], cwd=tree,
                       check=True)
    host = tree / HOST
    runner = (host / "run_uc8279c_a4.py").read_text()
    for old, new in BUS_EDITS:
        runner = replace_once(runner, old, new, "run_uc8279c_a4.py bus")
    runner = replace_once(runner, 'str(HERE / "test_uc8279c_a4.cpp")', repr(str(SEQUENCE_TEST)),
                          "run_uc8279c_a4.py test source")
    (host / "run_a4_sequence.py").write_text(runner)
    return host


def run(host):
    return subprocess.run([sys.executable, str(host / "run_a4_sequence.py")], cwd=host, capture_output=True,
                          text=True)


def main():
    with tempfile.TemporaryDirectory(prefix="sdk-a4-seq-") as directory:
        tree = Path(directory)
        host = prepare(tree)
        driver = tree / DRIVER
        original = driver.read_text()

        result = run(host)
        sys.stdout.write(result.stdout)
        if result.returncode != 0:
            sys.stderr.write(result.stderr)
            raise SystemExit("FAIL: the A4 display sequence breaks the controller rules")

        survivors = []
        for name, old, new in FAULTS:
            driver.write_text(replace_once(original, old, new, f"fault '{name}'"))
            caught = run(host).returncode != 0
            print(f"{'caught' if caught else 'MISSED'}: {name}")
            if not caught:
                survivors.append(name)
        driver.write_text(original)
        if survivors:
            raise SystemExit(f"FAIL: faults not caught: {', '.join(survivors)}")
    print(f"PASS: A4 display sequence, {len(FAULTS)} injected faults caught")


if __name__ == "__main__":
    main()
