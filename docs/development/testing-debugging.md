---
title: Testing & Debugging
parent: Development
nav_order: 4
---

# Testing and Debugging

OrbitInk runs on real hardware, so debugging usually combines local build checks, simulator checks, and on-device logs.

## Local checks

Make sure `clang-format` 21+ is installed and available in `PATH` before running the formatting step.
If needed, see [Getting Started](./getting-started.md).

```sh
./bin/clang-format-fix
pio check --fail-on-defect low --fail-on-defect medium --fail-on-defect high
pio run -e eego-a4-simulator
pio run -e eego_a4
```

`pio run` without `-e` builds the default environments listed in `platformio.ini`. Use it for a comprehensive build check, but prefer explicit environments while iterating.

To see how a change moves the complexity of the C/C++ files it touches (the CI "Complexity report" job shows the same, and refuses a new function above a threshold):

```sh
python3 -m pip install lizard==1.26.2
python3 scripts/complexity_report.py --base origin/develop --fail-on-new
```

It lists new or worse functions above CCN 15, 100 lines, nesting 4 or 6 parameters, functions moved to another file without change (historic complexity, not new), and files above 1,500 lines that grow.

Two more structure checks need no extra package:

```sh
python3 scripts/include_graph_report.py                      # lib/ -> src/ includes, module and file cycles
python3 scripts/firmware_resource_report.py .pio/build/eego_a4/firmware.elf --json after.json \
    --compare before.json --sizeof EpubReaderActivity         # regions, stack frames, sizeof (via the toolchain GDB)
```

CI fails when a library gains an include into `src/`. Frames are read from the `entry` instruction on the A4 (Xtensa) and from the prologue that lowers sp on the Metalio (RISC-V, including `cm.push`). A stack frame is the cost of one function: the margin a task really keeps is only known from its high-water mark on the device.

CI also holds two costs under a ceiling written in the repository:

```sh
python3 scripts/check_firmware_budget.py eego_a4 .pio/build/eego_a4   # image size and static internal RAM
python3 scripts/card_activity.py                                      # SD files, bytes and flushes of a fixed reading session
```

The ceilings are in `scripts/firmware_budget.json` and `scripts/card_activity_budget.json`. A change that needs more raises them in the same commit and says why; a change that saves a lot lowers them. The second script runs the built EEGO A4 simulator under `strace` (Linux). It counts what the firmware asks for, not SD commands or time: speed is measured on a reader, see [EEGO A4 performance notes](../eego-a4-performance.md#comparing-two-published-versions).

## Flash and monitor

Flash firmware:

```sh
pio run -e eego_a4 --target upload   # or -e metalio_eink4plus
```

Open serial monitor:

```sh
pio device monitor
```

Optional enhanced monitor:

```sh
python3 -m pip install pyserial colorama matplotlib
python3 scripts/debugging_monitor.py
```

## Touch keyboard diagnostic capture

On the keyboard diagnostic branch, closing a touch keyboard prints three `KBD`
summary lines. Counts and timings are collected in memory while typing; no typed
text, key values, coordinates, or passwords are logged by this diagnostic.

1. Build and flash the diagnostic revision, then connect the EEGO A4 with a USB
   data cable. Leave USB Drive mode closed so the firmware serial port is available.
2. In a terminal in the firmware checkout, run `pio device list`. Find the device's
   USB serial port (on macOS, usually `/dev/cu.usbmodem...`).
3. Start capture, replacing `PORT` with that port:

   ```sh
   pio device monitor -e eego_a4 --port PORT --baud 115200 --filter log2file
   ```

   The monitor prints the saved log path under `logs/device-monitor-*.log`.
4. Open an empty text keyboard, such as Library search. Tap `1234567890` twice
   with one thumb: 20 taps total. Wait a second and close the keyboard using the
   device's Home key. The three `KBD` lines appear when the keyboard exits.
5. Repeat once slowly and once at the speed that loses letters, using a fresh
   keyboard session each time. Record the displayed text for each run. Avoid
   corrections during the test so insertion counts can be compared with 20.
6. Press Ctrl+C to end capture. Send the saved log and the displayed text from
   both runs. No cache reset is required.

`contacts` and `multi` count observed contact sequences and transitions into
multiple contacts. `releases` counts the HAL's exposed release events;
`sdk_taps` and `mapped_taps` show taps accepted by each routing layer.
`actions` counts dispatched touch key actions, including controls;
`long_actions` is their long-press subset. `insertions` counts successful text
insert operations (a URL snippet is one operation).

`max_loop_gap_ms` measures the largest gap between keyboard loop calls;
`max_draw_ms` measures CPU drawing, and `max_display_ms` measures the display
submission/wait. These are observations from the firmware polling path, not a
trace of every controller frame: a contact never sampled by the firmware cannot
appear in the counters. Simulator compilation cannot verify hardware timing.

## Useful bug report contents

- Firmware version and build environment
- Exact steps to reproduce
- Expected vs actual behavior
- Serial logs from boot through failure
- Whether issue reproduces after clearing the affected book cache or using **Clear Reading Cache**

## Common troubleshooting references

- [Common Issues](https://github.com/Springwip/OrbitInk/wiki/Troubleshooting)
- [Simulator smoke modes](smoke-modes.md): which modes the CI runs, and why the others do not
