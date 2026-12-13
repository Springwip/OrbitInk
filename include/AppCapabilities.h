#pragma once

#ifndef CROSSINK_APP_CAP_USB_DRIVE
#error "Define CROSSINK_APP_CAP_USB_DRIVE as 0 or 1 in the PlatformIO environment"
#endif

#if CROSSINK_APP_CAP_USB_DRIVE != 0 && CROSSINK_APP_CAP_USB_DRIVE != 1
#error "CROSSINK_APP_CAP_USB_DRIVE must be 0 or 1"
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

// OrbitInk only builds for touch readers (EEGO A4, Metalio E-Ink 4 Plus): the app
// has no button-only UI. Native simulator BoardConfig deliberately has no
// FREEINK_CAP_TOUCH macro. Firmware builds must keep the app and SDK capability
// selections in lockstep.
#if !defined(SIMULATOR)
#include <BoardConfig.h>
#if !FREEINK_CAP_TOUCH
#error "OrbitInk targets touch readers only: FREEINK_CAP_TOUCH must be 1"
#endif
#if CROSSINK_APP_CAP_USB_DRIVE != FREEINK_CAP_USB_MSC
#error "CROSSINK_APP_CAP_USB_DRIVE must match FREEINK_CAP_USB_MSC"
#endif
#endif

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
