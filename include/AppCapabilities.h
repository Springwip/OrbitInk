#pragma once

// The app deliberately has a build-time touch capability, separate from a
// runtime probe. Button-only images must not retain the touch UI merely because
// the shared source tree also builds for Sticky.
#ifndef CROSSINK_APP_CAP_TOUCH
#error "Define CROSSINK_APP_CAP_TOUCH as 0 or 1 in the PlatformIO environment"
#endif

#if CROSSINK_APP_CAP_TOUCH != 0 && CROSSINK_APP_CAP_TOUCH != 1
#error "CROSSINK_APP_CAP_TOUCH must be 0 or 1"
#endif

#ifndef CROSSINK_APP_CAP_USB_DRIVE
#error "Define CROSSINK_APP_CAP_USB_DRIVE as 0 or 1 in the PlatformIO environment"
#endif

#if CROSSINK_APP_CAP_USB_DRIVE != 0 && CROSSINK_APP_CAP_USB_DRIVE != 1
#error "CROSSINK_APP_CAP_USB_DRIVE must be 0 or 1"
#endif

// The OPDS browser, its server settings and its /api/opds web endpoints. On by default;
// this fork's X3/X4 builds turn it off to fit the C3 app partition (platformio.ini).
// Only the entry points are guarded: with them gone, the linker drops the OPDS code,
// and saved servers stay on the card for a build that has OPDS again.
#ifndef CROSSINK_APP_CAP_OPDS
#define CROSSINK_APP_CAP_OPDS 1
#endif

#if CROSSINK_APP_CAP_OPDS != 0 && CROSSINK_APP_CAP_OPDS != 1
#error "CROSSINK_APP_CAP_OPDS must be 0 or 1"
#endif

// Online interface-language packs (Download Languages, What's New "Update <language>").
// Off by default: OrbitInk builds English and French into the firmware and publishes no
// language catalog (docs/development/localization-policy.md). With it off, the Settings
// row is hidden, What's New never offers a language download, and the language list it
// opens only switches between built-in languages. Interface languages from the SD card are
// not in the firmware either (ORBITINK_SD_UI_LANGUAGES in lib/I18n/I18n.h).
// Hyphenation pack downloads are not affected.
#ifndef ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS
#define ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS 0
#endif

#if ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS != 0 && ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS != 1
#error "ORBITINK_APP_CAP_LANGUAGE_DOWNLOADS must be 0 or 1"
#endif

// Native simulator BoardConfig deliberately has no FREEINK_CAP_TOUCH macro.
// Firmware builds must keep the app and SDK capability selections in lockstep.
#if !defined(SIMULATOR)
#include <BoardConfig.h>
#if CROSSINK_APP_CAP_TOUCH != FREEINK_CAP_TOUCH
#error "CROSSINK_APP_CAP_TOUCH must match FREEINK_CAP_TOUCH"
#endif
#if CROSSINK_APP_CAP_USB_DRIVE != FREEINK_CAP_USB_MSC
#error "CROSSINK_APP_CAP_USB_DRIVE must match FREEINK_CAP_USB_MSC"
#endif
#endif

// Every button-only reader uses the full-screen menu and its bounded sample preview.
#define CROSSINK_APP_READER_SAMPLE_PREVIEW (!CROSSINK_APP_CAP_TOUCH)

// UI density: 1 on high-density panels (Metalio E-Ink 4 Plus, 297 ppi), where the
// UI fonts and the layout constants that read ORBITINK_UI_PX() grow about 1.37x.
#ifndef ORBITINK_UI_DENSITY_HIGH
#define ORBITINK_UI_DENSITY_HIGH 0
#endif

#if ORBITINK_UI_DENSITY_HIGH != 0 && ORBITINK_UI_DENSITY_HIGH != 1
#error "ORBITINK_UI_DENSITY_HIGH must be 0 or 1"
#endif

// A layout length designed for the ~220 ppi panels, in pixels of this panel.
#if ORBITINK_UI_DENSITY_HIGH
#define ORBITINK_UI_PX(px) (((px) * 11 + 4) / 8)
#else
#define ORBITINK_UI_PX(px) (px)
#endif
