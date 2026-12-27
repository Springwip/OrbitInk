# OrbitInk — Engineering guide

Engineering rules for OrbitInk, a personal E-Ink firmware for the EEGO Reader A4 and the
Metalio E-Ink 4 Plus. Project goals and priorities are in [SCOPE.md](../../SCOPE.md).

## Architecture And Fast Navigation

Start narrow. Read the named entry point and its direct collaborators before
scanning a whole subsystem; `rg` exact symbols and `rg --files <directory>`
are the default discovery tools. The repository is intentionally split between
application policy here and reusable hardware/UI implementation in the nested
SDK.

| Area | Read first | Owns |
| --- | --- | --- |
| Boot/runtime | `src/main.cpp`, `src/CrossPointSettings.h`, `src/CrossPointState.h` | Hardware startup, app singletons, global input/power routing, resume and sleep policy. |
| Screen flow | `src/activities/Activity.h`, `src/activities/ActivityManager.{h,cpp}` | The activity stack, lifecycle, result callbacks, render scheduling, and top-level navigation factories. |
| Reading | `src/activities/reader/ReaderActivity.h`, the matching `EpubReaderActivity` or `TxtReaderActivity` | Reader UI, controls, progress, dictionary/clipping flows, and format dispatch. |
| EPUB engine | `lib/Epub/Epub.{h,cpp}`, `lib/Epub/Epub/` | ZIP/OPF/HTML/CSS parsing, layout, page model, hyphenation, images, and SD cache serialization. |
| UI and input | `src/components/UITheme.{h,cpp}`, `src/MappedInputManager.{h,cpp}`, `src/QuickActions.{h,cpp}` | App theme policy, logical buttons/gestures, shortcuts, and app-specific touch components. |
| Hardware boundary | `lib/hal/`, `include/AppCapabilities.h`, `include/DeviceCapabilities.h`, then `freeink-sdk/` | OrbitInk HAL wrappers and capability gating; display, storage, input, power, and board drivers live in the SDK. |
| Network and transfers | `src/activities/network/`, `src/network/CrossPointWebServer.{h,cpp}` | Wi-Fi flow, web/WebDAV/WebSocket transfer, OTA, Calibre, and USB Drive activities. |
| Persistence | `lib/Serialization/`, `src/*Store.*`, `src/clippings/`, [Data cache](https://github.com/Springwip/OrbitInk/wiki/Data-cache) | Settings/session data plus per-feature SD stores; EPUB cache is a separate layout/cache concern. |

### Runtime Boundaries

- `main.cpp` owns the global `renderer`, `mappedInputManager`, and `activityManager`; it initializes the device and calls the activity loop.
- `ActivityManager` owns activities with `std::unique_ptr`, applies push/pop/replace changes on the main loop, and renders on a dedicated FreeRTOS task. Do not mutate activity stack or renderer state from arbitrary tasks; use its request/navigation APIs and `RenderLock` contract.
- Activities are foreground-only screen controllers. Put durable setup in `onEnter()`, release resources in `onExit()`, and use `startActivityForResult()`/`setResult()` for nested flows rather than hand-rolled global state.
- The app uses `SETTINGS` for persisted preferences and `APP_STATE` for persisted session/runtime context. Before adding another store or global, search these and the existing `*Store` classes.
- Readers own reader interaction and persistence coordination; `lib/Epub` owns content parsing/layout/cache data. Keep UI policy out of the EPUB library and reusable device behavior out of app activities.
- App code should use `lib/hal` and FreeInkUI-facing abstractions. Change `freeink-sdk` only when behavior is broadly hardware/UI reusable; a parent-repo change must also advance the submodule gitlink to integrate an SDK fix.

### Directory And Generated-Asset Map

- `src/activities/{boot_sleep,home,reader,settings,network,util}`: screen controllers grouped by user flow.
- `src/components/`: shared app UI, themes, touch helpers, and generated icon headers. `src/util/` holds app-domain helpers such as dictionaries, cache utilities, navigation, and string/layout helpers.
- `lib/EpdFont`, `lib/GfxRenderer`, `lib/FsHelpers`, `lib/Memory`, `lib/I18n`, `lib/Serialization`, and `lib/Txt` are focused local libraries. Prefer extending the closest existing library over adding a cross-cutting helper.
- `freeink-sdk/` is a submodule providing the FreeInkUI, HAL-backed device drivers, board profiles, and network primitives. Check its pinned SHA with `git submodule status` before diagnosing or claiming an SDK integration.
- `scripts/dependencies.json` lists every third-party component, including code copied into `lib/`, the SDK, and the web portal. Change it with any version: CI runs `scripts/check_dependencies.py`, which compares it with the repository. Published advisories are looked up with the same script outside CI, because CI logs are public; never write about an advisory that applies and is not fixed in a commit, a comment, a test, or a log.
- `test/` is a native CMake/CTest suite with isolated target folders; `test/epubs-src/` contains fixture sources and `test/device/` contains device-oriented checks. `scripts/run_simulator_smoke_test.py` is the broad app-flow regression tripwire.
- `web/templates/`, `web/pages/`, and `web/assets/` are the editable web portal sources.
- Do not edit generated outputs: `src/network/html/*.generated.h` (from `scripts/build_web.py`), `lib/I18n/I18nKeys.h`, `I18nStrings.h`, and `I18nStrings.cpp` (from `scripts/gen_i18n.py`), icon headers listed by `src/components/icons/*.manifest` (from `scripts/generate_icons.py`), or EPUB hyphenation tries under `lib/Epub/Epub/hyphenation/generated/`.

### Target Selection

- `eego_a4` / `eego_a4-debug`: EEGO Reader A4, ESP32-S3 N16R8, touch, two page buttons, dedicated HSPI SD card, PSRAM framebuffer, USB Drive, RTC. `eego_a4-debug` adds performance traces and debug logs. The only firmware target published so far.
- Metalio E-Ink 4 Plus: ESP32-S31 with a 1216x684 parallel panel; developed in its own environment (`metalio_eink4plus`). Not validated on hardware before the device arrives.
- `eego-a4-simulator`: the native EEGO A4 profile that the host tests and integration scenarios run on. A simulator run is not a hardware validation.
- Code for the Xteink and other dropped readers is removed; the FreeInk SDK still carries their board profiles, which OrbitInk does not build.
- `platformio.ini` is the capability-source build matrix. Read the matching environment's flags before adding `#if` branches; use `AppCapabilities`/device capability helpers rather than duplicating macro checks in activities.

## Core Rules

- Never regress the EEGO A4: keep its existing optimizations, and measure on it before claiming a gain. Stability beats features.
- Keep device-specific code in hardware modules and capability-gated paths so both devices share one code base. Internal RAM is still limited: gate PSRAM-only allocations and handle their failure.
- Cite file paths and line numbers before proposing non-trivial changes.
- Do not assume ESP-IDF or SDK API availability. Verify in `freeink-sdk/` or the live code.
- Do not claim performance or memory wins without explaining the mechanism, such as reduced heap churn, flash vs DRAM placement, or smaller stack use.
- Justify new heap allocations or explain why stack/static storage is not suitable.
- After proposing or making a fix, say how to verify it on hardware.

## Firmware Notes

- [firmware-notes.md](firmware-notes.md) records durable repository-specific gotchas (simulator limits, SD card, TLS and heap findings). Add only reusable findings.

## Hardware Constraints

- EEGO Reader A4: ESP32-S3R8, dual-core Xtensa at up to 240 MHz with 8 MB PSRAM. PSRAM is slower than internal DRAM and is not suitable for every DMA, ISR, or latency-sensitive buffer.
- The EEGO A4 panel is 768x552 (1-bit framebuffer: `768 * 552 / 8 = 52992` bytes); the Metalio E-Ink 4 Plus (ESP32-S31, RISC-V, parallel panel) is 1216x684. Use runtime renderer dimensions because orientation and device profiles differ.
- Use one framebuffer only. The A4 places it in PSRAM via `FREEINK_FB_PSRAM`.
- Storage is exposed through SdFat, but the transport is device-specific (dedicated HSPI SD on the EEGO A4). On real hardware, only one reader can hold a file open at a time.

## Resource Rules

1. Keep local stack usage small. Anything meaningfully larger than 256 bytes should be justified.
2. Avoid repeated heap churn in loops. Allocate once in `onEnter()`, reuse, and free in `onExit()`.
3. Large constant tables should be `static const` so they live in flash, not DRAM.
4. Avoid `std::string` and Arduino `String` in hot paths. Prefer `string_view`, `char[]`, and `snprintf`.
5. All user-facing UI strings must use `tr(STR_*)`. Logs may be hardcoded.
6. Prefer `constexpr` for compile-time constants.
7. Reserve `std::vector` capacity before push loops.
8. Debounce persistent writes. Do not write progress on every page turn.
9. `new` is not nothrow on ESP32. With exceptions disabled, bare `new` calls `abort()` on allocation failure instead of returning `nullptr`. Use `new (std::nothrow)` or `makeUniqueNoThrow<T>()` from `lib/Memory/Memory.h` for fallible allocations.
10. Prefer `makeUniqueNoThrow<T>()` / `makeUniqueNoThrow<T[]>()` for owned heap allocations so cleanup is automatic on early returns.
11. Use raw `malloc` or `new (std::nothrow)` only when a C or SDK API takes ownership; add a short comment explaining that ownership transfer.
12. Treat PSRAM as a device capability, not a universal assumption. Keep internal-RAM use bounded and gate PSRAM-only allocations behind the relevant board/capability macro, and handle PSRAM allocation failure.

## HAL And Platform Rules

- Use HAL classes, not SDK classes, in app code.
- File I/O uses `FsFile`, not Arduino `File`.
- Always close files explicitly.
- Use `MappedInputManager::Button::*` enums for button logic.
- Name SD data folders only through `lib/StoragePaths/StoragePaths.h` (`ORBITINK_DATA_DIR "/settings.json"`,
  `ORBITINK_EXTRA_DIR`, `ORBITINK_STATS_BACKUP_DIR`, `ORBITINK_DATA_DIR_NAME`). `scripts/check_storage_paths.py`
  (CI, Translations job) refuses any other spelling of those folders in `src/`, `lib/` or `include/`. Test scripts
  that compile firmware code on their own need `-I lib/StoragePaths`.

## C++ / Embedded Gotchas

- `string_view::data()` is not null-terminated. Do not pass it directly to C APIs.
- ISR handlers need `IRAM_ATTR`, and ISR-read data must be in DRAM, not flash-only storage.
- Never call `xSemaphoreTake()` from an ISR. Use ISR-safe give APIs.
- Do not cast unaligned `uint8_t*` data to wider pointer types. Use `memcpy`.
- No exceptions. No `abort()`. Log before returning failure.
- Avoid `std::function` in hot paths and library code; prefer function pointers or a small context/callback struct.
- Keep template use deliberate. If a template is needed in shared code, consider explicit instantiation in a `.cpp` file to avoid repeated binary growth.

## Error Handling

- Prefer `LOG_ERR(...)` plus `return false` for recoverable failures.
- Prefer `LOG_ERR(...)` plus a known fallback when the app can continue safely.
- Use `assert(false)` only for truly impossible fatal states.
- Use `ESP.restart()` only for intentional recovery flows, such as completing OTA.
- Always log before returning failure from allocation, file, parse, network, or hardware paths.

## Activity Lifecycle

- Activities are heap-allocated but owned by `ActivityManager` `std::unique_ptr`s; do not manually delete them.
- Allocate long-lived buffers and tasks in `onEnter()`.
- Free resources in reverse order in `onExit()`.
- Delete FreeRTOS tasks before the activity is destroyed.
- Close open file handles in `onExit()`.
- Typical task stacks:
  - 2048 bytes for simple rendering work
  - 4096 bytes for network or EPUB parsing work

## UI And Input

- Do not hardcode screen dimensions like `800` or `480`; use renderer dimensions and orientation helpers.
- Use `renderer.getOrientedViewableTRBL()` for layout that must stay inside usable bezel-safe bounds.
- Screen calibration and the logical viewport: screens are laid out for the device's default calibration (`HalScreenCalibration::defaults()`, the renderer's design insets). When the saved calibration hides more, `GfxRenderer` moves logical `(0, 0)` by the surplus and shrinks `getScreenWidth()`/`getScreenHeight()`, so layouts keep their default geometry inside the visible area. Pixels outside the viewport are dropped, `tapToLogical()` clamps touches on the hidden border to the nearest edge, and `getViewableInsets()` is the calibration minus the surplus. Code that writes the framebuffer itself must add `getViewportX()`/`getViewportY()` (see `DirectPixelWriter`). Use `getCalibrationInsets()` only for the saved calibration (calibration screen, caches keyed on it); `setFullPanel(true)` turns the viewport off for the calibration screen. Layouts with absolute positions should give up width when `getScreenWidth()` is narrower than their reference frame. Native tests: `RendererViewportTest` in `test/epub_grayscale`.
- Use logical `MappedInputManager::Button::*` values in activities; raw hardware button indices belong only in button-mapping code.
- Route UI drawing through `UITheme` / `GUI` where practical so fonts, spacing, and orientation behavior stay consistent.
- User-facing text must be translated with `tr(STR_*)`; logs can remain hardcoded.

## Build And Verification

- PlatformIO is the source of truth. Personal overrides belong in `platformio.local.ini`.
- Host environment may be macOS, Linux, WSL, or Windows Git Bash. Check `uname -s` before recommending platform-specific shell commands.
- Logging uses `LOG_INF`, `LOG_DBG`, and `LOG_ERR`.
- The simulator env in this repo is `eego-a4-simulator`.
- For simulator work, build from this firmware repo unless the change belongs in `crossink-simulator` itself.
- Common validation commands:
  - `pio run -e eego-a4-simulator` for simulator-facing UI/reader work.
  - `pio run -e eego_a4` for the EEGO A4 firmware.
  - `pio check -e eego_a4 --fail-on-defect low --fail-on-defect medium --fail-on-defect high` for static analysis.
  - `find src lib include test -name "*.cpp" -o -name "*.h" | xargs clang-format -i` for formatting touched C++ files.
- For crash debugging, check serial logs, internal heap with `ESP.getFreeHeap()` and `ESP.getMaxAllocHeap()`, task stack high-water marks, and whether cache files need clearing. On S3 targets, also inspect PSRAM free space and largest allocatable block; abundant PSRAM does not prove that internal-RAM or DMA-capable allocations can succeed.
- Hardware verification should mention the concrete device path to test, expected UI/log behavior, and any cache reset needed.

## Generated Files

- Do not edit generated files directly.
- Web portal headers under `src/network/html/*.generated.h` are built by `scripts/build_web.py` from sources in `web/`: pages compose `web/templates/base.html` (shared chrome) with `web/pages/<slug>.{html,css,js}`, plus shared assets `web/assets/style.css` (served at `/style.css`) and `web/assets/logo.png` (served at `/logo.png`). Edit the `web/` sources, never the generated headers.
- I18n generated files under `lib/I18n/` come from `lib/I18n/translations/english.yaml` and `lib/I18n/languages.json` via `scripts/gen_i18n.py`. OrbitInk supports English and French only: `french.yaml` is built into the firmware with English, and every new or changed English key must be translated in French in the same change (`python3 scripts/check_translations.py`). Use a `_FORMAT` suffix for new printf-format keys. See [localization-policy.md](localization-policy.md) and [localization-glossary.md](localization-glossary.md).
- Icon headers are generated from the manifests in `src/components/icons/` with `scripts/generate_icons.py`; hyphenation trie headers are generated under `lib/Epub/Epub/hyphenation/generated/`. Edit their source manifests/data and regenerate.

## Cache Format

- EPUB cache lives under `.orbitink/epub_<hash>/`.
- If you change binary cache layouts, bump the format version first and document it in `docs/file-formats.md`.
- Cache identity is tied to the book path hash; moving or renaming a book creates a different cache.
- Clear the relevant `.orbitink/epub_<hash>/` cache when testing EPUB parser, layout, image, or binary cache format changes that may otherwise reuse stale output.

## Git Workflow

- Check `git status --short` before edits and before reporting results. Preserve unrelated user changes.
- Changes from other e-reader projects are ported selectively, only when they serve the two devices, the reading engine, BookOrbit, security or stability. Read the source pull request before porting, keep the original author in the commit, and state the reason when a change is rejected.
- Branch: `develop` is the only permanent branch (all development; beta, release-candidate and stable builds). No other branch is created without Springwip's approval, and no stable release is published without it. Process: [development cycle](../cycle-de-developpement.md).
- Commits are authored as Springwip.
- Before staging, ensure ignored/generated/local files such as `.pio/`, `*.generated.h`, `compile_commands.json`, and `platformio.local.ini` are not included.
- Branch names should use repo-style prefixes such as `feat/`, `fix/`, `docs/`, `refactor/`, `test/`, or `chore/`.
- Suggested commit messages should follow `<type>: <short summary>`, using types like `feat`, `fix`, `docs`, `refactor`, `test`, `chore`, or `perf`.

## Documentation

See the [documentation policy](./documentation-policy.md).

## Changelog

Add an entry to `CHANGELOG.md` for every user-facing feature or fix, grouped by type of change. The changelog records only OrbitInk's own changes; the pre-OrbitInk history is archived in `docs/history/` and must not be extended. Version numbers follow the [development cycle](../cycle-de-developpement.md#8-tags-releases-et-traçabilité).

### Changelog Guiding Principles

- Changelogs are _for humans_, not machines.
- There should be an entry for every single version.
- The same types of changes should be grouped.
- Versions and sections should be linkable.
- The latest version comes first.
- The release date of each version is displayed.

### Types of Changelog Changes

- Added - for new features.
- Changed - for changes in existing functionality.
- Deprecated - for soon-to-be removed features.
- Removed - for now removed features.
- Fixed - for any bug fixes.
- Security - in case of vulnerabilities.
