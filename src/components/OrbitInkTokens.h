#pragma once

#include "AppCapabilities.h"
#if ORBITINK_UI_DENSITY_HIGH
#include "components/icons/metalioBarIcons.h"
#include "components/icons/metalioCoverIcons.h"
#include "components/icons/metalioIcons.h"
#include "components/icons/metalioLargeIcons.h"
#else
#include "components/icons/orbitInkCoverIcons.h"
#include "components/icons/orbitInkIcons.h"
#include "components/icons/orbitInkLargeIcons.h"
#include "components/icons/orbitInkSmallIcons.h"
#endif

// OrbitInk R3 design tokens (design/orbitink-interface @ e08d8d7, responsive-layouts.md and
// components.md). Every R3 length is given in 552-unit portrait references, which are the EEGO
// A4's own pixels (238 ppi). The Metalio E-Ink 4 Plus (297 ppi) is almost exactly as wide in
// millimetres, so a reference length becomes 684/552 of itself there: the same physical size,
// never a smaller control. The Metalio's extra height holds more content, never a bigger A4.
//
// R3 rounds edges, not lengths: native x = round(x * s), right = round((x + w) * s), so two
// neighbouring boxes never overlap or leave a hairline. r3() rounds one edge; r3Span() the
// width or height between two edges.
namespace OrbitInkTokens {
constexpr int r3(const int reference) {
#if ORBITINK_UI_DENSITY_HIGH
  return (reference * 684 + 276) / 552;
#else
  return reference;
#endif
}
constexpr int r3Span(const int from, const int length) { return r3(from + length) - r3(from); }

// Outer margin: ~2.56 mm on the A4, 42 px (~3.6 mm) on the Metalio. A left-anchored reference x
// is given for the 24 margin, so it moves by kMarginShift with it: use r3x().
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kMargin = 42;
#else
constexpr int kMargin = r3(24);
#endif
constexpr int kMarginShift = kMargin - r3(24);
constexpr int r3x(const int reference) { return r3(reference) + kMarginShift; }
constexpr int kGap = r3(12);     // main gap between cards
constexpr int kAction = r3(76);  // minimum normal action, ~8.1 mm
// beta.4 design system: every separator and outline is one native black pixel on both
// panels; only the active-tab marker and a progress fill are thicker.
constexpr int kRule = 1;
constexpr int kFrame = 1;
// Greys of the Metalio's 16-level interface, from 0 (white) to 15 (black): the same calls on
// the A4 leave its rules and texts black and its paper white (GfxRenderer::toneInk()).
constexpr int kToneRule = 4;                                     // rules and outlines, as GfxRenderer::kRuleTone
constexpr int kRowIconGap = ORBITINK_UI_DENSITY_HIGH ? 17 : 12;  // a list row's icon to its label
constexpr int kToneQuiet = 11;                                   // secondary text
constexpr int kToneTrack = 3;                                    // the empty part of a track
constexpr int kToneBar = 8;                                      // the bars of a chart
// Surfaces, in sixteenths of a level (GfxRenderer::toneSurface()).
constexpr int kSurface = 16;
constexpr int kSurfaceLight = 9;
constexpr int kSurfaceDeep = 32;
constexpr int kSurfaceRadius = 5;
// Focus (physical buttons): a 2 px outline inset 2 px inside the focused target.
constexpr int kFocusStroke = 2;
constexpr int kFocusInset = 2;
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kTrack = 4;  // progress track height
#else
constexpr int kTrack = 6;
#endif
constexpr int kLinkGap = ORBITINK_UI_DENSITY_HIGH ? 10 : 4;  // a link's text to its chevron
constexpr int kCardRadius = 8;
constexpr int kButtonRadius = 5;
constexpr int kOutlineRadius = ORBITINK_UI_DENSITY_HIGH ? 2 : kButtonRadius;  // a quiet action

// Status band (responsive-layouts.md): y 0-46, the clock at the left, an optional charging
// glyph, Wi-Fi, the exact percentage and the three-segment battery at the right, a rule at 44.
constexpr int kStatusRuleY = r3(45);
constexpr int kStatusBand = r3(46);
constexpr int kStatusTextTop = r3(6);
constexpr int kStatusTextHeight = r3Span(6, 32);
constexpr int kStatusChargingX = r3(376) - kMarginShift;
constexpr int kStatusWifiX = r3(402) - kMarginShift;
constexpr int kStatusSmallIconY = r3(12);
constexpr int kStatusPercentX = r3(430) - kMarginShift;
constexpr int kStatusPercentWidth = r3Span(430, 58);
constexpr int kStatusBatteryX = r3(496) - kMarginShift;
constexpr int kStatusBatteryY = r3(12);

// Screen heading: the title's em box from y 52, the subtitle from 106, the action 76 x 76 at
// the right (452, 48). Header icons: the back arrow at (34, 67), the right action against the
// margin at (496, 67); the back hit box is 76 x 76 from (24, 44) and a title after it starts at
// x 95. The Metalio's heading is larger and has more air (its own native px, interface v10).
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kTitleTop = 73;
constexpr int kTitleHeight = 65;
constexpr int kTitleBaseline = 120;
constexpr int kBackTitleBaseline = 117;
constexpr int kSubtitleTop = 138;
constexpr int kHeaderActionY = 59;
constexpr int kHeaderBackIconX = 50;
constexpr int kHeaderIconY = 89;
constexpr int kTitleAfterBackX = 116;
#else
constexpr int kTitleTop = r3(52);
constexpr int kTitleHeight = r3Span(52, 56);
constexpr int kTitleBaseline = 92;
constexpr int kNoActionLift = 3;  // a header without an action is lower, and once more without a way back
constexpr int kSubtitleTop = r3(106);
constexpr int kHeaderActionY = r3(44);
constexpr int kHeaderBackIconX = r3(34);
constexpr int kHeaderIconY = 68;
constexpr int kTitleAfterBackX = r3(95);
#endif
constexpr int kSubtitleHeight = r3Span(106, 25);
constexpr int kHeaderActionX = r3(452) - kMarginShift;
constexpr int kHeaderActionInset = ORBITINK_UI_DENSITY_HIGH ? 6 : r3Span(522, 6);  // icon's right edge to the margin
// Content starts at y 124 (128 for a first control row); the scroll viewport stops 12 px
// above the navigation.
// List rows: normal rows and actions 76, settings rows 72, book rows 77 with a 42 x 63 cover;
// the progress track is 6 px (4 Metalio, without outline) in a 1 px black outline.
// Text tabs: 50 high, the active one bold over a 3 px marker, a rule under them all.
constexpr int kRow = ORBITINK_UI_DENSITY_HIGH ? 78 : 72;
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kContentTop = 164;
constexpr int kEmptyTop = 212;  // the symbol of an empty page
constexpr int kSettingsRow = 80;
constexpr int kBookRow = 95;
constexpr int kGroupLabelHeight = 50;
constexpr int kTabsTop = 164;
constexpr int kTabsHeight = 64;
#else
constexpr int kContentTop = r3(124);
constexpr int kEmptyTop = 139;
constexpr int kSettingsRow = r3(72);
constexpr int kBookRow = 77;
constexpr int kGroupLabelHeight = r3(34);
constexpr int kTabsTop = r3(119);
constexpr int kTabsHeight = r3Span(119, 50);
#endif

// Main navigation (components.md): a rule at the bar's top edge, four 126-wide cells within
// the margins, the current one marked by a 40 x 3 bar over its icon and a bold label.
constexpr int kNavHeight = ORBITINK_UI_DENSITY_HIGH ? 96 : 80;
constexpr int kNavMarkerWidth = r3Span(67, 40);
constexpr int kNavMarkerHeight = r3Span(689, 3);
constexpr int kNavIconOffset = r3(701) - r3(688);   // icon top, from the rule
constexpr int kNavLabelOffset = r3(732) - r3(688);  // label box top, from the rule
constexpr int kNavLabelHeight = r3Span(732, 27);

// Metric card (components.md): 246 x 120, 8 px radius, 2 px outline, icon and label on top.
constexpr int kMetricHeight = r3Span(374, 120);
constexpr int kMetricInset = r3(36) - r3(24);
constexpr int kMetricIconTop = r3(386) - r3(374);
constexpr int kMetricLabelX = r3(69) - r3(24);
constexpr int kMetricValueTop = r3(417) - r3(374);
constexpr int kMetricValueHeight = r3Span(417, 46);

// Icon sizes: 27 px on the A4, 34 on the Metalio (its own set, in 16 levels); the small
// glyphs 23 / 27, 23 in a link and 25 in the status band; the empty-state illustrations 38 / 48.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kIcon = 34;
constexpr int kSmallIcon = 27;
constexpr int kLargeIcon = 48;
#define ORBITINK_ICON(name) icon_oi_##name##_34
#define ORBITINK_SMALL_ICON(name) icon_oi_##name##_27
#define ORBITINK_LINK_ICON(name) icon_oi_##name##_23
#define ORBITINK_STATUS_ICON(name) icon_oi_##name##_25
#define ORBITINK_NAV_ICON(name) icon_oi_##name##_32
#define ORBITINK_LARGE_ICON(name) icon_oi_##name##_48
#else
constexpr int kIcon = 27;
constexpr int kSmallIcon = 23;
constexpr int kLargeIcon = 38;
#define ORBITINK_ICON(name) icon_oi_##name##_27
#define ORBITINK_SMALL_ICON(name) icon_oi_##name##_23
#define ORBITINK_LINK_ICON(name) icon_oi_##name##_23
#define ORBITINK_LARGE_ICON(name) icon_oi_##name##_38
#endif
}  // namespace OrbitInkTokens
