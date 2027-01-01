#include "KeyboardEntryActivity.h"

#include <BidiUtils.h>
#include <FreeInkUIIcon.h>
#include <HalGPIO.h>
#include <I18n.h>

#include <algorithm>
#include <cstring>

#include "DeviceCapabilities.h"
#include "KeyboardLayoutSet.h"
#include "KeyboardTipsLayout.h"
#include "MappedInputManager.h"
#include "components/OrbitInkTokens.h"
#include "components/OrbitInkType.h"
#include "components/OrbitInkUi.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "fontIds.h"
#ifdef SIMULATOR
#include "simulator/SimulatorTextInput.h"
#endif

namespace fui = freeink::ui;

namespace {

constexpr fui::ActionId ACTION_KEY = 1;
// The Metalio E-Ink 4 Plus takes 0.2 s to show a change: a key typed gives one frame, with its
// character and the key in black, instead of three (pressed, typed, back to white). The keys
// already on the screen stay there: drawing them again takes longer than showing the frame.
#if ORBITINK_UI_DENSITY_HIGH
constexpr bool SLOW_REFRESH = true;
#else
constexpr bool SLOW_REFRESH = false;
#endif
constexpr int KEYBOARD_MIN_GAP = 6;
constexpr int KEYBOARD_PANEL_PADDING = 4;
constexpr int BUTTON_KEY_HEIGHT = 42;
constexpr int BUTTON_KEYBOARD_HINT_GAP = 4;
constexpr int SIDE_HINT_CLEARANCE = 6;

int keyboardGap(const ThemeMetrics& metrics) { return std::max(metrics.keyboardKeySpacing, KEYBOARD_MIN_GAP); }

int keyboardKeysHeight(const ThemeMetrics& metrics, const int rows, const bool hasTouch) {
  const int keyHeight = hasTouch ? metrics.keyboardKeyHeight : BUTTON_KEY_HEIGHT;
  return rows * keyHeight + (rows > 1 ? (rows - 1) * keyboardGap(metrics) : 0) + KEYBOARD_PANEL_PADDING * 2;
}

// ---------------------------------------------------------------------------
// URL layers. The SDK builtin layouts have no URL variant (":", "/", ".", the
// snippet panel), so these are app-defined tables over the same public
// KeyboardLayout structs. URLs are ASCII, so the letter rows are EN-arranged
// regardless of UI language.
// ---------------------------------------------------------------------------

constexpr uint8_t URL_KEY_WIDTH = 2;
constexpr uint8_t URL_WIDE_CONTROL_WIDTH = 3;

#define UK(label, output, value) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, URL_KEY_WIDTH, true, nullptr }
#define UKA(label, output, value, alt) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, URL_KEY_WIDTH, true, alt }
#define UKW(label, output, value, units) \
  fui::KeyboardKey { label, output, fui::KeyKind::Normal, fui::StateNormal, value, units *URL_KEY_WIDTH, true, nullptr }
#define UKS(label, kind, value, units) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, units *URL_KEY_WIDTH, true, nullptr }
#define UK15(label, kind, value) \
  fui::KeyboardKey { label, nullptr, kind, fui::StateNormal, value, URL_WIDE_CONTROL_WIDTH, true, nullptr }

constexpr int16_t URL_PANEL_VALUE = -3;  // mirrors KeyboardEntryActivity::URL_PANEL_KEY

const fui::KeyboardKey URL_NUM_ROW[] = {UKA("1", "1", '1', "!"), UKA("2", "2", '2', "@"), UKA("3", "3", '3', "#"),
                                        UKA("4", "4", '4', "$"), UKA("5", "5", '5', "%"), UKA("6", "6", '6', "^"),
                                        UKA("7", "7", '7', "&"), UKA("8", "8", '8', "*"), UKA("9", "9", '9', "("),
                                        UKA("0", "0", '0', ")")};

const fui::KeyboardKey URL_ROW1[] = {UK("q", "q", 'q'), UK("w", "w", 'w'), UK("e", "e", 'e'), UK("r", "r", 'r'),
                                     UK("t", "t", 't'), UK("y", "y", 'y'), UK("u", "u", 'u'), UK("i", "i", 'i'),
                                     UK("o", "o", 'o'), UK("p", "p", 'p')};
const fui::KeyboardKey URL_ROW2[] = {UK("a", "a", 'a'), UK("s", "s", 's'), UK("d", "d", 'd'),
                                     UK("f", "f", 'f'), UK("g", "g", 'g'), UK("h", "h", 'h'),
                                     UK("j", "j", 'j'), UK("k", "k", 'k'), UK("l", "l", 'l')};
const fui::KeyboardKey URL_ROW3[] = {UK15(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT),
                                     UK("z", "z", 'z'),
                                     UK("x", "x", 'x'),
                                     UK("c", "c", 'c'),
                                     UK("v", "v", 'v'),
                                     UK("b", "b", 'b'),
                                     UK("n", "n", 'n'),
                                     UK("m", "m", 'm'),
                                     UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE)};
// URLs have no spaces, so the URL bottom row spends the space slot on ":",
// "/", "." and the snippet-panel toggle instead (the legacy keyboard did the
// same with its "URL" key).
const fui::KeyboardKey URL_BOTTOM[] = {UKS("?123", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                       UK(":", ":", ':'),
                                       UK("/", "/", '/'),
                                       UK(".", ".", '.'),
                                       UKW("URL", nullptr, URL_PANEL_VALUE, 3),
                                       UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

const fui::KeyboardKey URL_SHIFT_ROW1[] = {UK("Q", "Q", 'Q'), UK("W", "W", 'W'), UK("E", "E", 'E'), UK("R", "R", 'R'),
                                           UK("T", "T", 'T'), UK("Y", "Y", 'Y'), UK("U", "U", 'U'), UK("I", "I", 'I'),
                                           UK("O", "O", 'O'), UK("P", "P", 'P')};
const fui::KeyboardKey URL_SHIFT_ROW2[] = {UK("A", "A", 'A'), UK("S", "S", 'S'), UK("D", "D", 'D'),
                                           UK("F", "F", 'F'), UK("G", "G", 'G'), UK("H", "H", 'H'),
                                           UK("J", "J", 'J'), UK("K", "K", 'K'), UK("L", "L", 'L')};
const fui::KeyboardKey URL_SHIFT_ROW3[] = {UK15(nullptr, fui::KeyKind::Shift, fui::QWERTY_KEY_SHIFT),
                                           UK("Z", "Z", 'Z'),
                                           UK("X", "X", 'X'),
                                           UK("C", "C", 'C'),
                                           UK("V", "V", 'V'),
                                           UK("B", "B", 'B'),
                                           UK("N", "N", 'N'),
                                           UK("M", "M", 'M'),
                                           UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE)};

// Snippet keys: multi-character outputs, stable ids above the localized-key
// range so they never collide with layout key ids.
const fui::KeyboardKey URL_SNIP_ROW1[] = {UK("https://", "https://", 2001), UK("www.", "www.", 2002),
                                          UK(".com", ".com", 2003)};
const fui::KeyboardKey URL_SNIP_ROW2[] = {UK("http://", "http://", 2004), UK("192.168.", "192.168.", 2005),
                                          UK(".org", ".org", 2006)};
const fui::KeyboardKey URL_SNIP_ROW3[] = {UK("/opds", "/opds", 2007), UK(":8080", ":8080", 2008),
                                          UK(".net", ".net", 2009)};
const fui::KeyboardKey URL_SNIP_BOTTOM[] = {UKS("abc", fui::KeyKind::Mode, fui::QWERTY_KEY_MODE, 2),
                                            UKW("URL", nullptr, URL_PANEL_VALUE, 3),
                                            UK15("Del", fui::KeyKind::Delete, fui::QWERTY_KEY_BACKSPACE),
                                            UKS("OK", fui::KeyKind::Ok, fui::QWERTY_KEY_ENTER, 2)};

#undef UK
#undef UKA
#undef UKW
#undef UKS
#undef UK15

const fui::KeyboardRow URL_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_ROW1, 10, 0}, {URL_ROW2, 9, 1}, {URL_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SHIFT_ROWS[] = {
    {URL_NUM_ROW, 10, 0}, {URL_SHIFT_ROW1, 10, 0}, {URL_SHIFT_ROW2, 9, 1}, {URL_SHIFT_ROW3, 9, 0}, {URL_BOTTOM, 6, 0}};
const fui::KeyboardRow URL_SNIP_ROWS[] = {
    {URL_SNIP_ROW1, 3, 0}, {URL_SNIP_ROW2, 3, 0}, {URL_SNIP_ROW3, 3, 0}, {URL_SNIP_BOTTOM, 4, 0}};

const fui::KeyboardLayout URL_LAYOUT{URL_ROWS, 5};
const fui::KeyboardLayout URL_SHIFT_LAYOUT{URL_SHIFT_ROWS, 5};
const fui::KeyboardLayout URL_SNIPPET_LAYOUT{URL_SNIP_ROWS, 4};

// The touch layout, from the page's top: the field's label, the field, the button; the keys from
// its foot.
#if ORBITINK_UI_DENSITY_HIGH
constexpr int kLabelBaseline = 188, kFieldTop = 207, kFieldHeight = 76, kFieldPadding = 12;
constexpr int kSubmitGap = 12, kSubmitHeight = 76;
// Keys the size of a fingertip: the page is taller than the EEGO A4's, not wider, so they grow
// upwards and take most of its margins.
constexpr int kKeysInset = 20, kKeysMargin = 14, kKeysHeight = 440, kKeysBottom = 31;
constexpr int kKeyGap = 5, kKeyRowGap = 8, kKeyRadius = 4;
constexpr int FIELD_CLEARANCE = kKeysInset;  // the keys' panel starts above them
int keyFont() { return uiFont(UiFace::Sans600, 42); }
#else
constexpr int kLabelBaseline = 129, kFieldTop = 147, kFieldHeight = 54, kFieldPadding = 12;
constexpr int kSubmitGap = 13, kSubmitHeight = 59;
constexpr int kKeysMargin = OrbitInkTokens::kMargin, kKeysHeight = 310, kKeysBottom = 30;
constexpr int kKeyGap = 4, kKeyRowGap = 6, kKeyRadius = 5;
constexpr int FIELD_CLEARANCE = 0;
#endif

}  // namespace

void KeyboardEntryActivity::onEnter() {
  Activity::onEnter();
  r3Layout = mappedInput.hasTouchHardware() && UITheme::hasBookOrbitHome() &&
             renderer.getOrientation() == GfxRenderer::Orientation::Portrait;
  fieldFont = UI_12_FONT_ID;
#if ORBITINK_UI_DENSITY_HIGH
  if (r3Layout) fieldFont = OrbitInkType::body();
#endif
  inputLineHeight = renderer.getLineHeight(fieldFont);
  pendingFeedback = 0;
  flashShownAt = 0;
  drawnKeys = 0;
  feedbackSequence = 0;
  cursorPos = text.length();
  layoutId = inputType == InputType::Url ? fui::KeyboardLayoutId::QwertyEn : keyboard_layouts::startingLayout();
  const uint16_t enabledLayouts = keyboard_layouts::enabled();
  showLangKey = (enabledLayouts & (enabledLayouts - 1)) != 0;
  shifted = false;
  symbols = false;
  urlPanel = false;
  cursorMode = false;
  togglePos = false;
  passwordVisible = false;
  selRow = 0;
  selCol = 0;
  buttonSelectionVisible = !mappedInput.hasTouchHardware();
  delPressCount = 0;
  hintVisible = false;
  hintShowTime = 0;
  rightHeld = false;
  rightLongHandled = false;
  savedCursorPos = 0;
  rightStartCursorPos = 0;
  touchRouter.reset();
  touchRouter.holdMs = TOUCH_LONG_PRESS_MS;
  touchRouter.overrideHoldMs = TOUCH_DEL_LONG_PRESS_MS;
  interactionsReady = false;
  requestUpdate();
}

void KeyboardEntryActivity::onExit() { Activity::onExit(); }

void KeyboardEntryActivity::showTouchFeedback(const int16_t value) {
  // Keep zero reserved for no feedback, including after sequence wraparound.
  feedbackSequence = feedbackSequence == UINT16_MAX ? 1 : feedbackSequence + 1;
  pendingFeedback.store((static_cast<uint32_t>(feedbackSequence) << 16) | static_cast<uint16_t>(value));
  requestUpdate();
}

const fui::KeyboardLayout& KeyboardEntryActivity::currentLayout() const {
  if (symbols) return fui::builtinKeyboardLayout(layoutId, shifted, true);
  if (inputType == InputType::Url) {
    if (urlPanel) return URL_SNIPPET_LAYOUT;
    return shifted ? URL_SHIFT_LAYOUT : URL_LAYOUT;
  }
  // R3 drops the digit row (the ?123 page carries the digits) so the letters keep their size.
  return fui::builtinKeyboardLayout(layoutId, shifted, false, /*numberRow=*/!r3Layout, showLangKey);
}

const fui::KeyboardKey* KeyboardEntryActivity::selectedKey() const {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return nullptr;
  const fui::KeyboardRow& row = layout.rows[selRow];
  if (selCol < 0 || selCol >= row.count) return nullptr;
  return &row.keys[selCol];
}

int KeyboardEntryActivity::selectedLogicalIndex() const {
  const fui::KeyboardLayout& layout = currentLayout();
  int index = 0;
  for (int r = 0; r < selRow && r < layout.rowCount; r++) {
    index += layout.rows[r].count;
  }
  return index + selCol;
}

void KeyboardEntryActivity::clampSelection() {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) {
    selRow = 0;
    selCol = 0;
    return;
  }
  if (selRow < 0) selRow = 0;
  if (selRow >= layout.rowCount) selRow = layout.rowCount - 1;
  const int cols = layout.rows[selRow].count;
  if (selCol < 0) selCol = 0;
  if (selCol >= cols) selCol = cols > 0 ? cols - 1 : 0;
}

void KeyboardEntryActivity::moveSelectionRow(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) return;
  buttonSelectionVisible = true;
  const int oldCols = selRow < layout.rowCount ? layout.rows[selRow].count : 1;
  selRow = (selRow + delta + layout.rowCount) % layout.rowCount;
  const int newCols = layout.rows[selRow].count;
  // Proportional column mapping keeps vertical travel intuitive between rows
  // of different key counts (e.g. a 10-key letter row over a 6-key bottom row).
  if (oldCols > 0 && newCols > 0 && oldCols != newCols) {
    selCol = selCol * newCols / oldCols;
  }
  clampSelection();
}

void KeyboardEntryActivity::moveSelectionCol(const int delta) {
  const fui::KeyboardLayout& layout = currentLayout();
  if (selRow < 0 || selRow >= layout.rowCount) return;
  const int cols = layout.rows[selRow].count;
  if (cols <= 0) return;
  buttonSelectionVisible = true;
  selCol = (selCol + delta + cols) % cols;
}

bool KeyboardEntryActivity::syncSelectionToValue(const int16_t value) {
  const fui::KeyboardLayout& layout = currentLayout();
  for (int r = 0; r < layout.rowCount; r++) {
    for (int c = 0; c < layout.rows[r].count; c++) {
      if (layout.rows[r].keys[c].value == value) {
        selRow = r;
        selCol = c;
        return true;
      }
    }
  }
  return false;
}

size_t KeyboardEntryActivity::utf8Prev(const std::string& s, size_t pos) {
  if (pos == 0) return 0;
  pos--;
  while (pos > 0 && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos--;
  return pos;
}

size_t KeyboardEntryActivity::utf8Next(const std::string& s, size_t pos) {
  if (pos >= s.length()) return s.length();
  pos++;
  while (pos < s.length() && (static_cast<uint8_t>(s[pos]) & 0xC0) == 0x80) pos++;
  return pos;
}

void KeyboardEntryActivity::insertUtf8(const char* out) {
  if (!out || !*out) return;
  const size_t n = strlen(out);
  if (maxLength != 0 && text.length() + n > maxLength) return;
  const std::lock_guard<std::mutex> lock(textLock);
  if (cursorPos > text.length()) cursorPos = text.length();
  text.insert(cursorPos, out, n);
  cursorPos += n;
}

void KeyboardEntryActivity::clearText() {
  const std::lock_guard<std::mutex> lock(textLock);
  text.clear();
  cursorPos = 0;
}

bool KeyboardEntryActivity::backspaceUtf8() {
  if (text.empty() || cursorPos == 0) return false;
  const size_t prev = utf8Prev(text, cursorPos);
  const std::lock_guard<std::mutex> lock(textLock);
  text.erase(prev, cursorPos - prev);
  cursorPos = prev;
  return true;
}

bool KeyboardEntryActivity::activateValue(const int16_t value, const bool longPress) {
  switch (value) {
    case fui::QWERTY_KEY_SHIFT:
      delPressCount = 0;
      hintVisible = false;
      // Letters: case toggle. Symbols: pages between "?123" and "#+=".
      shifted = !shifted;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_MODE:
      delPressCount = 0;
      hintVisible = false;
      if (urlPanel) {
        urlPanel = false;
      } else {
        symbols = !symbols;
        shifted = false;
      }
      clampSelection();
      return true;
    case fui::QWERTY_KEY_LANG: {
      delPressCount = 0;
      hintVisible = false;
      const auto nextLayout = keyboard_layouts::next(layoutId);
      if (nextLayout == layoutId) return false;
      layoutId = nextLayout;
      shifted = false;
      clampSelection();
      return true;
    }
    case URL_PANEL_KEY:
      delPressCount = 0;
      hintVisible = false;
      urlPanel = !urlPanel;
      symbols = false;
      shifted = false;
      clampSelection();
      return true;
    case fui::QWERTY_KEY_ENTER:
      if (text.length() < minLength) return true;
      onComplete(text);
      return false;
    case fui::QWERTY_KEY_BACKSPACE:
      if (longPress) {
        clearText();
        return true;
      }
      delPressCount++;
      if (delPressCount >= 2) {
        hintVisible = true;
        hintShowTime = millis();
      }
      backspaceUtf8();
      return true;
    default: {
      delPressCount = 0;
      hintVisible = false;
      const fui::KeyboardLayout& layer = currentLayout();
      // keyboardAltOutputFor covers explicit alts and the letter case-flip.
      const char* out = longPress ? fui::keyboardAltOutputFor(layer, value) : nullptr;
      if (!out) out = fui::keyboardOutputFor(layer, value);
      if (!out) return false;
      insertUtf8(out);
      if (shifted && !symbols) {
        shifted = false;  // shift auto-releases after one character
        clampSelection();
      }
      return true;
    }
  }
}

bool KeyboardEntryActivity::clearAllOrAltOnSelected() {
  const fui::KeyboardKey* key = selectedKey();
  if (!key) return false;
  if (key->value == fui::QWERTY_KEY_BACKSPACE) {
    clearText();
    return true;
  }
  // Explicit alts and the letter case-flip, same as touch long-press.
  const char* alt = fui::keyboardAltOutputFor(currentLayout(), key->value);
  if (alt) {
    insertUtf8(alt);
    return true;
  }
  return false;
}

std::string KeyboardEntryActivity::displayTextFor(std::string shown, const size_t cursor) const {
  if (inputType != InputType::Password || passwordVisible) return shown;

  // Keep byte offsets aligned with text, but never reveal a lone UTF-8 byte.
  const size_t revealEnd = cursorMode ? 0 : std::min(cursor, shown.length());
  const size_t revealStart = utf8Prev(shown, revealEnd);
  for (size_t i = 0; i < shown.length(); i++) {
    if (i < revealStart || i >= revealEnd) shown[i] = '*';
  }
  return shown;
}

int KeyboardEntryActivity::measureRange(std::string& s, const int start, const int end) const {
  if (end <= start) return 0;
  // s[end] is writable even at s.length() (the terminator slot); only '\0' may
  // be written there, which is exactly what the measurement needs.
  const char saved = s[end];
  s[end] = '\0';
  const int width = renderer.getTextAdvanceX(fieldFont, s.c_str() + start, EpdFontFamily::REGULAR);
  s[end] = saved;
  return width;
}

bool KeyboardEntryActivity::rangeIsRtl(std::string& s, const int start, const int end) const {
  if (end <= start) return false;
  const char saved = s[end];
  s[end] = '\0';
  const bool isRtl = BidiUtils::detectParagraphLevel(s.c_str() + start, 0, end - start) != 0;
  s[end] = saved;
  return isRtl;
}

int KeyboardEntryActivity::lineBreakEnd(std::string& s, const int start, const int maxWidth) const {
  const int len = static_cast<int>(s.length());
  if (measureRange(s, start, len) <= maxWidth) return len;
  int lo = start + 1;
  int hi = len - 1;
  int best = start + 1;
  while (lo <= hi) {
    const int mid = lo + (hi - lo) / 2;
    if (measureRange(s, start, mid) <= maxWidth) {
      best = mid;
      lo = mid + 1;
    } else {
      hi = mid - 1;
    }
  }

  // The byte-index search can stop inside a character; snap back to a boundary,
  // keeping one whole character so the wrap loop always advances.
  const int firstCharEnd = static_cast<int>(utf8Next(s, static_cast<size_t>(start)));
  while (best > start && (static_cast<uint8_t>(s[best]) & 0xC0) == 0x80) best--;
  // Widths measured mid-character are unreliable, so the search can overshoot.
  while (best > firstCharEnd && measureRange(s, start, best) > maxWidth) {
    best = static_cast<int>(utf8Prev(s, static_cast<size_t>(best)));
  }
  return best < firstCharEnd ? firstCharEnd : best;
}

KeyboardEntryActivity::InputFieldTouchTarget KeyboardEntryActivity::inputFieldTouchTargetFromPoint(
    const int x, const int y, size_t& position) const {
  // Key taps are the overwhelmingly common case; they land on the keyboard,
  // never the text field, so skip the wrap/measure work entirely.
  if (y >= keyboardRect().y) return InputFieldTouchTarget::None;

  const int pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();

  const int lineHeight = inputLineHeight;
  const int inputStartY = inputTop();

  const int effectiveMargin = textFieldMargin();
  const int toggleGap = inputType == InputType::Password ? 4 : 0;
  const int toggleReserve =
      inputType == InputType::Password
          ? std::max(renderer.getTextWidth(fieldFont, "[abc]"), renderer.getTextWidth(fieldFont, "[***]")) + toggleGap
          : 0;
  const int textAreaWidth = pageWidth - 2 * effectiveMargin - toggleReserve;
  const int maxLineWidth = textAreaWidth;
  const bool centerText = centeredText();
  std::string displayText = displayTextFor(text, cursorPos);

  int lineStartIdx = 0;
  int lineY = inputStartY;
  int lastLineStartIdx = 0;
  int lastLineEndIdx = static_cast<int>(displayText.length());
  int lastLineStartX = effectiveMargin;
  int lastLineWidth = 0;

  while (true) {
    const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
    const int textWidth = measureRange(displayText, lineStartIdx, lineEndIdx);
    const bool isLastLine = lineEndIdx == static_cast<int>(displayText.length());
    if (isLastLine && inputType == InputType::Password && x >= effectiveMargin + maxLineWidth &&
        x < pageWidth - effectiveMargin && y >= lineY - metrics.verticalSpacing &&
        y < lineY + lineHeight + metrics.verticalSpacing) {
      return InputFieldTouchTarget::PasswordToggle;
    }

    const int lineStartX = centerText ? effectiveMargin + (maxLineWidth - textWidth) / 2 : effectiveMargin;
    const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);
    lastLineStartIdx = lineStartIdx;
    lastLineEndIdx = lineEndIdx;
    lastLineStartX = lineStartX;
    lastLineWidth = textWidth;

    if (y >= lineY - metrics.verticalSpacing && y < lineY + lineHeight + metrics.verticalSpacing) {
      if (x <= lineStartX) {
        position = static_cast<size_t>(isRtl ? lineEndIdx : lineStartIdx);
        return InputFieldTouchTarget::Cursor;
      }
      if (x >= lineStartX + textWidth) {
        position = static_cast<size_t>(isRtl ? lineStartIdx : lineEndIdx);
        return InputFieldTouchTarget::Cursor;
      }

      int previousWidth = 0;
      for (int i = lineStartIdx; i < lineEndIdx;) {
        const int next = static_cast<int>(utf8Next(displayText, static_cast<size_t>(i)));
        const int nextWidth = measureRange(displayText, lineStartIdx, next);
        const int halfAdvance = (nextWidth - previousWidth) / 2;
        const int midpoint =
            isRtl ? lineStartX + textWidth - previousWidth - halfAdvance : lineStartX + previousWidth + halfAdvance;
        if ((isRtl && x >= midpoint) || (!isRtl && x < midpoint)) {
          position = static_cast<size_t>(i);
          return InputFieldTouchTarget::Cursor;
        }
        previousWidth = nextWidth;
        i = next;
      }
      position = static_cast<size_t>(lineEndIdx);
      return InputFieldTouchTarget::Cursor;
    }

    if (lineEndIdx == static_cast<int>(displayText.length())) {
      break;
    }

    lineY += lineHeight;
    lineStartIdx = lineEndIdx;
  }

  const int underlineBottom = lineY + lineHeight + metrics.verticalSpacing + 8;
  if (y >= inputStartY - metrics.verticalSpacing && y < underlineBottom && x >= effectiveMargin &&
      x < effectiveMargin + maxLineWidth + toggleReserve) {
    const bool isRtl = rangeIsRtl(displayText, lastLineStartIdx, lastLineEndIdx);
    const bool insideText = x < lastLineStartX + lastLineWidth;
    position = static_cast<size_t>(insideText == isRtl ? lastLineEndIdx : lastLineStartIdx);
    return InputFieldTouchTarget::Cursor;
  }

  return InputFieldTouchTarget::None;
}

int KeyboardEntryActivity::inputTop() const {
  if (r3Layout) {
    return kFieldTop + std::max(0, (kFieldHeight - inputLineHeight) / 2);
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  return TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing +
         metrics.verticalSpacing * 4 + metrics.keyboardVerticalOffset;
}

bool KeyboardEntryActivity::centeredText() const {
  return !r3Layout && UITheme::getInstance().getMetrics().keyboardCenteredText;
}

int KeyboardEntryActivity::textFieldMargin() const {
  if (r3Layout) return OrbitInkTokens::kMargin + kFieldPadding;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  int available = width;
  if (deviceUsesSideButtonHintGutters(gpio)) available -= 2 * metrics.sideButtonHintsWidth;
  const int legacy = (width - available * metrics.keyboardTextFieldWidthPercent / 100) / 2;
  const auto edges = renderer.getViewableInsets().rotated(static_cast<unsigned>(renderer.getOrientation())).edges;
  const int sideHints = deviceUsesSideButtonHintGutters(gpio) ? metrics.sideButtonHintsWidth : 0;
  return std::max(legacy, static_cast<int>(std::max(edges[1], edges[3])) + sideHints);
}

fui::Rect KeyboardEntryActivity::keyboardRect() const {
  if (r3Layout) {
    // Four rows of keys at the foot of the page.
    const int height = kKeysHeight;
    const int top = renderer.getScreenHeight() - kKeysBottom - height;
    return fui::Rect{static_cast<int16_t>(kKeysMargin), static_cast<int16_t>(top),
                     static_cast<int16_t>(renderer.getScreenWidth() - 2 * kKeysMargin), static_cast<int16_t>(height)};
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int rows = currentLayout().rowCount;
  const bool hasTouch = mappedInput.hasTouchHardware();
  const int height = keyboardKeysHeight(metrics, rows, hasTouch);
  const int hintGap = hasTouch ? metrics.verticalSpacing - metrics.keyboardVerticalOffset : BUTTON_KEYBOARD_HINT_GAP;
  const auto safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int bottom = safe.y + safe.height;
  int y = bottom - height - hintGap;
  if (hasTouch) {
    const int inputStartY = TouchHeaderBackButton::contentTop(renderer, mappedInput) + metrics.verticalSpacing * 5 +
                            metrics.keyboardVerticalOffset;
    const int inputBottom = inputStartY + inputLineHeight + metrics.verticalSpacing + 8;
    y = std::max(y, inputBottom);
  }
  y = std::max(safe.y, std::min(y, bottom));
  return fui::Rect{static_cast<int16_t>(safe.x), static_cast<int16_t>(y), static_cast<int16_t>(safe.width),
                   static_cast<int16_t>(std::max(0, hasTouch ? bottom - y : std::min(height, bottom - y)))};
}

void KeyboardEntryActivity::loop() {
#ifdef SIMULATOR
  // Scripted "ms:TEXT:value": typed and confirmed as a user would (n° 14).
  if (std::string typed; simulator_text_input::takeDue(typed)) {
    clearText();
    insertUtf8((maxLength > 0 ? typed.substr(0, maxLength) : typed).c_str());  // 0: no limit
    if (text.length() >= minLength) {
      onComplete(text);
      return;
    }
    requestUpdate();  // too short to confirm, like the OK key: left in the field
  }
#endif
  if (r3Layout) {
    using namespace OrbitInkTokens;
    if (mappedInput.wasTapInRect(kMargin, r3(48), r3Span(24, 76), r3Span(48, 76))) {
      onCancel();
      return;
    }
    const Rect submit = submitRect();
    if (mappedInput.wasTapInRect(submit.x, submit.y, submit.width, submit.height)) {
      activateValue(fui::QWERTY_KEY_ENTER, false);
      return;
    }
  } else if (TouchHeaderBackButton::wasTapped(mappedInput, renderer)) {
    onCancel();
    return;
  }

  int tx = 0;
  int ty = 0;

  if (mappedInput.wasScreenTapped(tx, ty)) {
    size_t touchedCursorPos = 0;
    const InputFieldTouchTarget inputTarget = inputFieldTouchTargetFromPoint(tx, ty, touchedCursorPos);
    if (inputTarget == InputFieldTouchTarget::PasswordToggle) {
      buttonSelectionVisible = false;
      passwordVisible = !passwordVisible;
      togglePos = false;
      hintVisible = false;
      requestUpdate();
      return;
    }
    if (inputTarget == InputFieldTouchTarget::Cursor) {
      buttonSelectionVisible = false;
      cursorPos = std::min(touchedCursorPos, text.length());
      cursorMode = false;
      togglePos = false;
      hintVisible = false;
      // The masked text field maps taps per byte; snap back to a boundary so
      // the cursor never lands inside a multi-byte character.
      while (cursorPos > 0 && cursorPos < text.length() && (static_cast<uint8_t>(text[cursorPos]) & 0xC0) == 0x80) {
        cursorPos--;
      }
      touchRouter.reset();
      requestUpdate();
      return;
    }
  }

  if (!cursorMode && interactionsReady.load(std::memory_order_acquire)) {
    unsigned long touchHeldMs = 0;
    const bool tapCandidate = mappedInput.isScreenTouchTapCandidate(tx, ty, touchHeldMs);
    int tapX = 0;
    int tapY = 0;
    const bool tapped = mappedInput.wasScreenTapped(tapX, tapY);
    int hx = 0;
    int hy = 0;
    const bool inContact = mappedInput.isScreenTouchHeld(hx, hy);

    const fui::TouchHoldRouter::Result result =
        touchRouter.update(interactions, tapCandidate, static_cast<int16_t>(tx), static_cast<int16_t>(ty), tapped,
                           static_cast<int16_t>(tapX), static_cast<int16_t>(tapY), inContact, millis());
    if (result.activeChanged && interactions.activeIndex() >= 0) {
      buttonSelectionVisible = false;
      if (!SLOW_REFRESH) showTouchFeedback(interactions.publishedData()[interactions.activeIndex()].value);
    }
#if ORBITINK_HW_TEST
    // Times and results only: never which key.
    if (inContact != logContact) {
      logContact = inContact;
      LOG_INF("HWT", "Keyboard contact %s, tap %d, key %d", inContact ? "down" : "up", tapped, bool(result.event));
    }
#endif
    if (result.event) {
      buttonSelectionVisible = false;
      showTouchFeedback(result.event.value);
      syncSelectionToValue(result.event.value);
      if (activateValue(result.event.value, result.event.longPress)) {
        requestUpdate();
      }
      return;
    }
    // Feedback requests coalesce while the panel is busy; input keeps polling.
    if (tapCandidate || tapped) {
      return;
    }
  }

  if (!cursorMode && mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    upHeld = true;
    upLongHandled = false;
  }

  if (upHeld && !upLongHandled && mappedInput.isPressed(MappedInputManager::Button::Up) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    cursorMode = true;
    upLongHandled = true;
    hintVisible = true;
    hintShowTime = millis();
    requestUpdate();
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    if (upHeld && !upLongHandled && !cursorMode) {
      moveSelectionRow(-1);
      requestUpdate();
    }
    upHeld = false;
    upLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    downHeld = true;
    if (cursorMode) {
      togglePos = false;
      passwordVisible = false;
      cursorMode = false;
      buttonSelectionVisible = true;
      hintVisible = false;
      downLongHandled = true;
      requestUpdate();
    } else {
      downLongHandled = false;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    if (downHeld && !downLongHandled && !cursorMode) {
      moveSelectionRow(1);
      requestUpdate();
    }
    downHeld = false;
    downLongHandled = false;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] {
    if (cursorMode) return;
    moveSelectionCol(-1);
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    if (cursorMode) {
      if (togglePos) {
        cursorPos = savedCursorPos;
        togglePos = false;
        requestUpdate();
      } else if (cursorPos > 0) {
        cursorPos = utf8Prev(text, cursorPos);
        requestUpdate();
      }
    }
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      rightHeld = true;
      rightLongHandled = false;
      rightStartCursorPos = cursorPos;
    }
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this] {
    if (cursorMode) return;
    moveSelectionCol(1);
    requestUpdate();
  });

  if (rightHeld && !rightLongHandled && mappedInput.isPressed(MappedInputManager::Button::Right) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (cursorMode && inputType == InputType::Password && !togglePos) {
      savedCursorPos = rightStartCursorPos;
      togglePos = true;
      rightLongHandled = true;
      requestUpdate();
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    if (cursorMode && inputType == InputType::Password) {
      rightHeld = false;
      rightLongHandled = false;
    }
    if (cursorMode && !togglePos && cursorPos < text.length()) {
      cursorPos = utf8Next(text, cursorPos);
      requestUpdate();
    }
    if (cursorMode) return;
    rightHeld = false;
    rightLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    if (mappedInput.hasTouchHardware() && !buttonSelectionVisible.load()) {
      // Touch typing hides the button focus. Reveal it first so Confirm cannot
      // activate a key whose selection is not visible.
      buttonSelectionVisible = true;
      requestUpdate();
    } else {
      confirmHeld = true;
      confirmLongHandled = false;
    }
  }

  const fui::KeyboardKey* selKey = selectedKey();
  const bool selectedDel = selKey && selKey->value == fui::QWERTY_KEY_BACKSPACE;

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > DEL_LONG_PRESS_MS && selectedDel) {
    clearAllOrAltOnSelected();
    confirmLongHandled = true;
    requestUpdate();
  }

  if (confirmHeld && !confirmLongHandled && mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() > LONG_PRESS_MS) {
    if (!selectedDel && clearAllOrAltOnSelected()) {
      requestUpdate();
      confirmLongHandled = true;
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (confirmHeld && !confirmLongHandled && !cursorMode) {
      if (selKey && activateValue(selKey->value, false)) {
        requestUpdate();
      }
    } else if (confirmHeld && !confirmLongHandled && cursorMode && inputType == InputType::Password && togglePos) {
      passwordVisible = !passwordVisible;
      requestUpdate();
    }
    confirmHeld = false;
    confirmLongHandled = false;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    mappedInput.suppressNextBackRelease();
    onCancel();
  }

  // The last key typed turns white again once the typing stops.
  if (const uint32_t shown = flashShownAt.load(); shown && millis() - shown > 1000) {
    flashShownAt = 0;
    requestUpdate();
  }

  if (hintVisible && !cursorMode && millis() - hintShowTime > 4000) {
    hintVisible = false;
    requestUpdate();
  }
}

void KeyboardEntryActivity::render(RenderLock&&) {
  const uint32_t feedback = pendingFeedback.load();
  flashShownAt = 0;
  const int keysTop = keyboardRect().y;
  const uint32_t keys = 1u + static_cast<uint32_t>(layoutId) * 8 + shifted * 4 + symbols * 2 + urlPanel;
  // Never on the A4, where the analyzer sees a constant.
  const bool onlyField = SLOW_REFRESH && r3Layout && !cursorMode && !buttonSelectionVisible.load() &&
                         keys == drawnKeys && renderer.framesShown() == drawnFrame;
  // cppcheck-suppress knownConditionTrueFalse
  if (onlyField) {
    const int height = keysTop - FIELD_CLEARANCE - kFieldTop;
    renderer.toneReset(0, kFieldTop, renderer.getScreenWidth(), height, 0);
    renderer.fillRect(0, kFieldTop, renderer.getScreenWidth(), height, false);
  } else {
    renderer.clearScreen();
  }

  const auto pageWidth = renderer.getScreenWidth();
  const auto& metrics = UITheme::getInstance().getMetrics();

  // cppcheck-suppress knownConditionTrueFalse
  if (onlyField) {
    // The header and the keys are on the screen.
  } else if (r3Layout) {
    renderR3Chrome();
  } else {
    const Rect header = TouchHeaderBackButton::headerRect(renderer, mappedInput);
    if (mappedInput.hasTouchHardware()) {
      TouchHeaderBackButton::draw(renderer, header, title.c_str(), false);
    } else {
      GUI.drawHeader(renderer, header, title.c_str());
    }
  }

  const int lineHeight = inputLineHeight;
  const int inputStartY = inputTop();
  int inputHeight = 0;

  // The keys go on writing in the field while this frame is drawn: it shows one state of it.
  std::string typed;
  size_t cursor = 0;
  {
    const std::lock_guard<std::mutex> lock(textLock);
    typed = text;
    cursor = cursorPos;
  }
  std::string displayText = displayTextFor(typed, cursor);

  const bool isPassword = (inputType == InputType::Password);
  const int effectiveMargin = textFieldMargin();
  const int toggleGap = isPassword ? 4 : 0;
  const int toggleReserve =
      isPassword
          ? std::max(renderer.getTextWidth(fieldFont, "[abc]"), renderer.getTextWidth(fieldFont, "[***]")) + toggleGap
          : 0;
  const int textAreaWidth = pageWidth - 2 * effectiveMargin - toggleReserve;
  const int maxLineWidth = textAreaWidth;
  const bool centerText = centeredText();

  // The cursor spans a whole code point: a lone byte of it renders as a replacement glyph.
  // Masking is per byte, so displayText keeps text's length and the same span applies to both.
  const size_t cursorCharBytes = (cursor < typed.length()) ? utf8Next(typed, cursor) - cursor : 0;
  char cursorChar[8] = {};         // the character under the cursor
  char displayCursorChar[8] = {};  // same span of displayText, masked for passwords
  if (cursorCharBytes > 0) {
    const size_t n = std::min(cursorCharBytes, sizeof(cursorChar) - 1);
    memcpy(cursorChar, typed.data() + cursor, n);
    memcpy(displayCursorChar, displayText.data() + cursor, n);
  }

  int cursorCharWidth = 6;
  if (cursorCharBytes > 0) {
    int w = renderer.getTextWidth(fieldFont, cursorChar);
    if (w > cursorCharWidth) cursorCharWidth = w;
  }

  int lineStartIdx = 0;
  int textWidth = 0;
  int cursorPixelX = effectiveMargin;
  int cursorLineY = inputStartY;
  bool cursorDrawn = false;

  while (true) {
    const int lineEndIdx = lineBreakEnd(displayText, lineStartIdx, maxLineWidth);
    const std::string lineText = displayText.substr(lineStartIdx, lineEndIdx - lineStartIdx);
    textWidth = renderer.getTextAdvanceX(fieldFont, lineText.c_str(), EpdFontFamily::REGULAR);
    {
      const bool isRtl = rangeIsRtl(displayText, lineStartIdx, lineEndIdx);
      const int lineStartX = centerText ? effectiveMargin + (maxLineWidth - textWidth) / 2 : effectiveMargin;
      const bool isLastLine = (lineEndIdx == static_cast<int>(displayText.length()));
      bool isCursorLine = false;
      if (!cursorDrawn && cursor >= lineStartIdx && (isLastLine ? cursor <= lineEndIdx : cursor < lineEndIdx)) {
        std::string beforeCursor;
        if (isPassword && !passwordVisible && cursorMode) {
          beforeCursor = std::string(cursor - lineStartIdx, '*');
        } else {
          beforeCursor = displayText.substr(lineStartIdx, cursor - lineStartIdx);
        }
        int beforeWidth = renderer.getTextAdvanceX(fieldFont, beforeCursor.c_str(), EpdFontFamily::REGULAR);
        int throughCursorWidth = beforeWidth;
        int kernOffset = 0;
        if (cursorCharBytes > 0) {
          std::string beforeAndCursor = beforeCursor + displayCursorChar;
          throughCursorWidth = renderer.getTextAdvanceX(fieldFont, beforeAndCursor.c_str(), EpdFontFamily::REGULAR);
          int charAdvance = renderer.getTextAdvanceX(fieldFont, displayCursorChar, EpdFontFamily::REGULAR);
          kernOffset = throughCursorWidth - beforeWidth - charAdvance;
        }
        if (isRtl) {
          const int logicalWidth = cursorMode && cursorCharBytes > 0 ? throughCursorWidth : beforeWidth;
          cursorPixelX = lineStartX + textWidth - logicalWidth;
        } else {
          cursorPixelX = lineStartX + beforeWidth + kernOffset;
        }
        cursorLineY = inputStartY + inputHeight;
        cursorDrawn = true;
        isCursorLine = true;
      }

      if (isCursorLine && cursorMode && isPassword && !passwordVisible && !togglePos) {
        // Draw text in 3 parts to avoid block cursor overflowing onto next char.
        // displayText uses '*' for all chars; actual char may be wider than '*'.
        // Part 1: chars before cursor position
        const std::string part1 = displayText.substr(lineStartIdx, cursor - lineStartIdx);
        renderer.drawText(fieldFont, lineStartX, inputStartY + inputHeight, part1.c_str());
        // Part 2: skip cursor slot (block + actual char drawn later)
        // Part 3: chars after cursor position (skip char under cursor), starting at cursorPixelX + cursorCharWidth
        const int afterStart = static_cast<int>(cursor + cursorCharBytes);
        const int afterEnd = lineEndIdx;
        if (afterStart < afterEnd) {
          const std::string part3 = displayText.substr(afterStart, afterEnd - afterStart);
          renderer.drawText(fieldFont, cursorPixelX + cursorCharWidth, inputStartY + inputHeight, part3.c_str());
        }
      } else {
        renderer.drawText(fieldFont, lineStartX, inputStartY + inputHeight, lineText.c_str());
      }
      if (lineEndIdx == static_cast<int>(displayText.length())) {
        break;
      }

      inputHeight += lineHeight;
      lineStartIdx = lineEndIdx;
    }
  }

  const int fieldWidth = (inputHeight > 0) ? maxLineWidth : textWidth;
  const int lineMargin = effectiveMargin;
  if (r3Layout) {
    // The outlined field, growing with the lines, and the button under it.
    using namespace OrbitInkTokens;
    fieldBottom = kFieldTop + kFieldHeight + inputHeight;
    renderer.drawRect(kMargin, kFieldTop, pageWidth - 2 * kMargin, kFieldHeight + inputHeight,
                      cursorMode ? 2 * kFrame : kFrame, true);
    if (displayText.empty()) {
      const int x = effectiveMargin + 2;
      OrbitInkUi::drawText(renderer, fieldFont, Rect{x, kFieldTop, pageWidth - kMargin - x, kFieldHeight},
                           OrbitInkUi::middleBaseline(renderer, fieldFont, kFieldTop, kFieldHeight),
                           tr(STR_KEYBOARD_PLACEHOLDER));
    }
    OrbitInkUi::drawButton(renderer, submitRect(), submitText(), true);
  } else {
    GUI.drawTextField(renderer, Rect{0, inputStartY, pageWidth, inputHeight}, fieldWidth, cursorMode, lineMargin,
                      pageWidth - 2 * lineMargin);
  }

  if (cursorMode && !togglePos && cursor <= displayText.length()) {
    static constexpr int blockPadding = 1;
    renderer.fillRect(cursorPixelX - blockPadding, cursorLineY, cursorCharWidth + blockPadding * 2, lineHeight, true);
    if (cursorCharBytes > 0) {
      renderer.drawText(fieldFont, cursorPixelX, cursorLineY, cursorChar, false);
    }
  } else if (cursor <= displayText.length()) {
    static constexpr int serifW = 3;
    const int cX = cursorPixelX;
    const int cY = cursorLineY;
    const int cBottom = cursorLineY + lineHeight - 1;
    renderer.fillRect(cX, cY, 2, lineHeight, true);
    renderer.drawLine(cX - serifW, cY, cX - 1, cY, 2, true);
    renderer.drawLine(cX + 1, cY, cX + serifW, cY, 2, true);
    renderer.drawLine(cX - serifW, cBottom, cX - 1, cBottom, 2, true);
    renderer.drawLine(cX + 1, cBottom, cX + serifW, cBottom, 2, true);
  }

  if (isPassword) {
    const char* toggleLabel = passwordVisible ? "[***]" : "[abc]";
    const int toggleWidth = renderer.getTextWidth(fieldFont, toggleLabel);
    const int toggleX = pageWidth - effectiveMargin - toggleWidth;
    const int toggleY = inputStartY + inputHeight;
    const bool toggleSelected = cursorMode && togglePos;

    if (toggleSelected) {
      renderer.fillRect(toggleX - 2, toggleY, toggleWidth + 5, lineHeight + 3, true);
      renderer.drawText(fieldFont, toggleX, toggleY, toggleLabel, false);
    } else {
      renderer.drawText(fieldFont, toggleX, toggleY, toggleLabel, true);
    }
  }

  if (!mappedInput.hasTouchHardware() && hintVisible && cursorMode && !typed.empty()) {
    const int hintLh = renderer.getLineHeight(SMALL_FONT_ID);
    const int underlineY = inputStartY + inputHeight + lineHeight + metrics.verticalSpacing;
    const int hintY = underlineY + 4;
    int hintLineY = hintY;
    if (inputType == InputType::Password && togglePos) {
      renderer.drawCenteredText(
          SMALL_FONT_ID, hintLineY,
          passwordVisible ? tr(STR_KB_HINT_TOGGLE_HIDE_PASSWORD) : tr(STR_KB_HINT_TOGGLE_SHOW_PASSWORD), true);
      hintLineY += hintLh;
      renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_RETURN_CURSOR), true);
    } else {
      renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, tr(STR_KB_HINT_MOVE_CURSOR), true);
      hintLineY += hintLh;
      if (inputType == InputType::Password) {
        const char* passTip = passwordVisible ? tr(STR_KB_HINT_HIDE_PASSWORD) : tr(STR_KB_HINT_SHOW_PASSWORD);
        renderer.drawCenteredText(SMALL_FONT_ID, hintLineY, passTip, true);
      }
    }
  }

  // cppcheck-suppress knownConditionTrueFalse
  if (onlyField) {
    showKeyTyped(feedback);
    finishFrame(feedback);
    return;
  }

  const fui::Rect kbRect = keyboardRect();
  // R3 keys fill their whole band (four rows of about 70 reference px).
  const int keysHeight =
      r3Layout ? static_cast<int>(kbRect.height)
               : std::min(keyboardKeysHeight(metrics, currentLayout().rowCount, mappedInput.hasTouchHardware()),
                          static_cast<int>(kbRect.height));
  const auto orientation = renderer.getOrientation();
  const bool sideHintsOverlapKeys =
      deviceUsesSideButtonHintGutters(gpio) && (orientation == GfxRenderer::Orientation::LandscapeClockwise ||
                                                orientation == GfxRenderer::Orientation::LandscapeCounterClockwise);
  const int sideInset = sideHintsOverlapKeys ? metrics.sideButtonHintsWidth + SIDE_HINT_CLEARANCE : 0;
  const fui::Rect keysRect{static_cast<int16_t>(kbRect.x + sideInset),
                           static_cast<int16_t>(kbRect.y + (kbRect.height - keysHeight) / 2),
                           static_cast<int16_t>(kbRect.width - 2 * sideInset), static_cast<int16_t>(keysHeight)};

  const int tipsLh = renderer.getLineHeight(SMALL_FONT_ID);
  const int underlineBottom = inputStartY + inputHeight + lineHeight + metrics.verticalSpacing + 4;
  auto drawTip = [&](const char* tip, int y) {
    const auto safe = UITheme::getInstance().getScreenSafeArea(renderer);
    GUI.drawHelpText(renderer, Rect{safe.x, y, safe.width, tipsLh}, tip);
  };

  const int tipsY = keyboardTipsY(underlineBottom, kbRect.y, tipsLh, cursorMode, isPassword, urlPanel, symbols,
                                  inputType == InputType::Url);
  if (!mappedInput.hasTouchHardware() && tipsY >= 0) {
    int y = tipsY;
    drawTip(tr(STR_KB_TIPS), y);
    y += tipsLh;
    if (!cursorMode) {
      drawTip(tr(STR_KB_HINT_EDIT_ENTRY), y);
      y += tipsLh;
    }
    if (cursorMode) {
      drawTip(tr(STR_KB_HINT_RETURN_KEYBOARD), y);
    } else if (urlPanel) {
      drawTip(tr(STR_KB_HINT_EXIT_URL_MODE), y);
      y += tipsLh;
      if (!typed.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else if (symbols) {
      if (!typed.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    } else {
      const char* altCharTip;
      if (inputType == InputType::Url) {
        altCharTip = tr(STR_KB_HINT_SECONDARY_CHAR);
      } else if (shifted) {
        altCharTip = tr(STR_KB_HINT_LOWER_SECONDARY);
      } else {
        altCharTip = tr(STR_KB_HINT_UPPER_SECONDARY);
      }
      drawTip(altCharTip, y);
      y += tipsLh;
      if (inputType == InputType::Url) {
        drawTip(tr(STR_KB_HINT_URL_SNIPPETS), y);
        y += tipsLh;
      }
      if (!typed.empty()) {
        drawTip(tr(STR_KB_HINT_CLEAR_TEXT), y);
      }
    }
  }

  // The FreeInkUI keyboard draws the keys and registers their hit rects into
  // `interactions`; loop() routes touch snapshots against the last published
  // table while this render builds the next generation.
  fui::GfxRendererTarget target(renderer);
  target.setFont(fui::GfxRendererTarget::FONT_SMALL, SMALL_FONT_ID);
#if ORBITINK_UI_DENSITY_HIGH
  target.setFont(fui::GfxRendererTarget::FONT_BODY, r3Layout ? keyFont() : fieldFont);
  target.setFont(fui::GfxRendererTarget::FONT_TITLE, OrbitInkType::strong());
  if (r3Layout) target.setFont(fui::GfxRendererTarget::FONT_SMALL, OrbitInkType::meta());
#else
  target.setFont(fui::GfxRendererTarget::FONT_BODY, fieldFont);
#endif
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  auto& frameInteractions = paintInteractions;
  frameInteractions.clearFlash();
  if (!SLOW_REFRESH && feedback && !cursorMode && !buttonSelectionVisible.load()) {
    frameInteractions.setFlash(ACTION_KEY, static_cast<int16_t>(feedback & 0xFFFF));
  }
  fui::Frame<56> frame(target, device, noInput, frameInteractions);

  fui::KeyboardProps props;
  const fui::KeyboardLayout& layout = currentLayout();
  props.layout = &layout;
  // Match the bottom row's outer edges to the ten-key letter row. Control-only
  // rows otherwise fill the whole panel, even when their key weights shrink.
  fui::KeyboardRow compactRows[5];
  fui::KeyboardKey compactBottomKeys[4];
  fui::KeyboardLayout compactLayout;
  if (layoutId == fui::KeyboardLayoutId::QwertyEn && inputType != InputType::Url && !symbols && layout.rowCount == 5) {
    const auto& bottomRow = layout.rows[4];
    const uint8_t spaceIndex = bottomRow.count >= 2 ? static_cast<uint8_t>(bottomRow.count - 2) : 0;
    if ((bottomRow.count == 3 || bottomRow.count == 4) && bottomRow.keys &&
        bottomRow.keys[0].kind == fui::KeyKind::Mode && bottomRow.keys[spaceIndex].kind == fui::KeyKind::Space &&
        bottomRow.keys[bottomRow.count - 1].kind == fui::KeyKind::Ok) {
      constexpr int BOTTOM_UNIT_PX = 3;
      constexpr int LETTER_ROW_UNITS = 20;  // Ten English keys, two units each.
      constexpr int LETTER_ROW_GAPS = 9;
      const int gap = keyboardGap(metrics);
      const int contentWidth = keysRect.width - props.padding.left - props.padding.right;
      const int letterUnit = (contentWidth - LETTER_ROW_GAPS * gap) / LETTER_ROW_UNITS;
      const int letterInset = (contentWidth - (LETTER_ROW_UNITS * letterUnit + LETTER_ROW_GAPS * gap)) / 2;
      const int insetUnits = (letterInset + BOTTOM_UNIT_PX / 2) / BOTTOM_UNIT_PX;
      const int bottomUnits = (contentWidth - (bottomRow.count - 1) * gap) / BOTTOM_UNIT_PX - 2 * insetUnits;
      const int modeUnits = std::max(
          (3 * bottomUnits + LETTER_ROW_UNITS / 2) / LETTER_ROW_UNITS,
          (renderer.getTextWidth(fieldFont, tr(STR_KEY_MODE_SYMBOLS)) + 8 + BOTTOM_UNIT_PX - 1) / BOTTOM_UNIT_PX);
      const int okUnits =
          std::max((3 * bottomUnits + LETTER_ROW_UNITS / 2) / LETTER_ROW_UNITS,
                   (renderer.getTextWidth(fieldFont, tr(STR_OK)) + 8 + BOTTOM_UNIT_PX - 1) / BOTTOM_UNIT_PX);
      const int langUnits = bottomRow.count == 4 ? (2 * bottomUnits + LETTER_ROW_UNITS / 2) / LETTER_ROW_UNITS : 0;
      const int spaceUnits = bottomUnits - modeUnits - okUnits - langUnits;
      if (spaceUnits > 0 && spaceUnits <= UINT8_MAX && modeUnits <= UINT8_MAX && okUnits <= UINT8_MAX &&
          langUnits <= UINT8_MAX) {
        std::copy_n(layout.rows, layout.rowCount, compactRows);
        std::copy_n(bottomRow.keys, bottomRow.count, compactBottomKeys);
        compactRows[4].insetUnits = static_cast<uint8_t>(insetUnits);
        compactBottomKeys[0].widthUnits = static_cast<uint8_t>(modeUnits);
        if (bottomRow.count == 4) compactBottomKeys[1].widthUnits = static_cast<uint8_t>(langUnits);
        compactBottomKeys[spaceIndex].widthUnits = static_cast<uint8_t>(spaceUnits);
        compactBottomKeys[bottomRow.count - 1].widthUnits = static_cast<uint8_t>(okUnits);
        compactRows[4].keys = compactBottomKeys;
        compactLayout = {compactRows, layout.rowCount};
        props.layout = &compactLayout;
      }
    }
  }
  props.keyAction = ACTION_KEY;  // one action id; loop() dispatches on key value
  props.okLabel = r3Layout ? tr(STR_KEY_DONE) : tr(STR_OK);
  if (r3Layout) props.spaceLabel = tr(STR_KEY_SPACE);
  // Match the label to the layer the mode key leads back from: the symbols
  // layer and the URL snippet panel both label it "abc" in the static tables.
  props.modeLabel =
      (symbols || (inputType == InputType::Url && urlPanel)) ? tr(STR_KEY_MODE_ABC) : tr(STR_KEY_MODE_SYMBOLS);
  props.inputMask = static_cast<uint16_t>(fui::InputTouch | fui::InputLongPress);
  props.selectedIndex =
      (cursorMode || !buttonSelectionVisible.load()) ? -1 : static_cast<int16_t>(selectedLogicalIndex());
  props.labelText.font = layoutId == fui::KeyboardLayoutId::ArabicAr && !symbols ? fui::GfxRendererTarget::FONT_SMALL
                                                                                 : fui::GfxRendererTarget::FONT_BODY;
  props.altText.font = fui::GfxRendererTarget::FONT_SMALL;
  props.gap = props.rowGap = static_cast<int16_t>(keyboardGap(metrics));
  if (urlPanel) props.uniformKeyWidth = false;
  if (r3Layout) {
    // White keys with a 1 px outline.
    using namespace OrbitInkTokens;
    fui::StyleSet styles;
    styles.normal.background = fui::Paint::solid(fui::Color::White);
    styles.normal.border = fui::Paint::solid(fui::Color::Black);
    styles.normal.borderWidth = static_cast<uint8_t>(kFrame);
    styles.selected = styles.normal;
    styles.selected.background = fui::Paint::solid(fui::Color::Black);
    styles.selected.foreground = fui::Paint::solid(fui::Color::White);
    styles.active = styles.selected;
    styles.focused = styles.normal;
    styles.focused.borderWidth = static_cast<uint8_t>(2 * kFrame);
    styles.disabled = styles.normal;
    styles.explicitlySet = true;
    props.keyStyles = styles;
    props.keyRadius = kKeyRadius;
    props.padding = fui::Insets{0, 0, 0, 0};
    props.gap = kKeyGap;
    props.rowGap = kKeyRowGap;
    props.background = fui::Paint::none();
#if ORBITINK_UI_DENSITY_HIGH
    // The words (?123, Space) stay in the text size.
    props.controlText = props.labelText;
    props.controlText.font = fui::GfxRendererTarget::FONT_TITLE;
    props.altLabelGap = 0;
#endif
  }
  if (!mappedInput.hasTouchHardware()) {
    props.background = fui::Paint::none();
    props.altHintRightPadding = 5;
  }
  frame.target().fill(kbRect, props.background);
  // The SDK fills the keys rect with this paint too. The outer fill already
  // covers it and the surrounding panel, so avoid drawing that area twice.
  props.background = fui::Paint::none();
  // Fingers land low on the bottom row (occlusion) and there is no key below
  // to catch the miss — extend its hit band down to the button hints bar.
  const auto safeBottom = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int calibratedBottom = safeBottom.y + safeBottom.height;
  props.bottomHitOverflow = static_cast<int16_t>(std::max(0, calibratedBottom - keysRect.bottom()));
  fui::keyboard(frame, keysRect, props);
  if (r3Layout) {
    drawR3KeyTones(frameInteractions.data(), frameInteractions.count());
    drawR3OkKey(frameInteractions.data(), frameInteractions.count());
  }
  interactions.beginPublishCycle();
  interactions.clear();
  for (size_t i = 0; i < frameInteractions.count(); ++i) {
    interactions.addInteraction(frameInteractions.data()[i]);
  }
  interactions.publish();
  interactionsReady.store(true, std::memory_order_release);

  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), tr(STR_DIR_LEFT),
                                            tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  GUI.drawSideButtonHints(renderer, ">", "<");

  drawnKeys = cursorMode || buttonSelectionVisible.load() ? 0 : keys;
  blackKey = {};
  if (drawnKeys) showKeyTyped(feedback);
  finishFrame(feedback);
}

void KeyboardEntryActivity::showKeyTyped(const uint32_t feedback) {
  if (!SLOW_REFRESH || !r3Layout) return;
  const auto invert = [this] {
    if (blackKey.width > 0) renderer.invertRect(blackKey.x, blackKey.y, blackKey.width, blackKey.height);
  };
  invert();  // back to white
  blackKey = {};
  const auto value = static_cast<int16_t>(feedback & 0xFFFF);
  if (!feedback || value == fui::QWERTY_KEY_ENTER) return;  // that key is black already
  const auto* hits = interactions.publishedData();
  for (size_t i = 0; i < interactions.publishedCount(); ++i) {
    if (hits[i].action != ACTION_KEY || hits[i].value != value) continue;
    const auto& r = hits[i].rect;
    // Inside the outline; the last row's rectangle can go below the key.
    constexpr int inset = kKeyRadius + 1;
    const int height = std::min<int>(r.height, keyboardRect().bottom() - r.y);
    blackKey = Rect{r.x + inset, r.y + inset, r.width - 2 * inset, height - 2 * inset};
    invert();
    return;
  }
}

void KeyboardEntryActivity::finishFrame(const uint32_t feedback) {
  renderer.displayBuffer();
  drawnFrame = renderer.framesShown();
  // Only acknowledge the frame actually displayed. A newer press (including
  // the same key again) must survive an older refresh completing.
  uint32_t expected = feedback;
  if (feedback && pendingFeedback.compare_exchange_strong(expected, 0)) {
    if (SLOW_REFRESH) {
      flashShownAt = std::max<uint32_t>(millis(), 1);
    } else {
      requestUpdate();  // Remove the flash even if typing has stopped.
    }
  }
}

void KeyboardEntryActivity::renderR3Chrome() {
  OrbitInkUi::drawStatusBand(renderer);
  OrbitInkUi::drawHeader(renderer, title.c_str(), true);
  if (fieldLabel) {
    const int width = renderer.getScreenWidth() - 2 * OrbitInkTokens::kMargin;
    OrbitInkUi::drawText(renderer, OrbitInkType::meta(), Rect{OrbitInkTokens::kMargin, 0, width, kFieldTop},
                         kLabelBaseline, fieldLabel);
  }
#if ORBITINK_UI_DENSITY_HIGH
  // The keys' grey panel, up to the page's edges.
  const int top = keyboardRect().y - kKeysInset;
  const int width = renderer.getScreenWidth();
  renderer.toneSurface(0, top, width, renderer.getScreenHeight() - top, OrbitInkTokens::kSurfaceLight);
  OrbitInkUi::drawRule(renderer, 0, top, width);
#endif
}

KeyboardEntryActivity& KeyboardEntryActivity::forSearch() {
  fieldLabel = tr(STR_SEARCH_FIELD_LABEL);
  submitLabel = tr(STR_SEARCH);
  return *this;
}

const char* KeyboardEntryActivity::submitText() const { return submitLabel ? submitLabel : tr(STR_KEY_DONE); }

Rect KeyboardEntryActivity::submitRect() const {
  using namespace OrbitInkTokens;
  const int full = renderer.getScreenWidth() - 2 * kMargin;
#if ORBITINK_UI_DENSITY_HIGH
  constexpr int kPadding = 24;
  const int width = std::min(full, renderer.getTextWidth(OrbitInkType::action(), submitText()) + 2 * kPadding);
#else
  const int width = full;
#endif
  return Rect{kMargin, fieldBottom.load() + kSubmitGap, width, kSubmitHeight};
}

void KeyboardEntryActivity::drawR3KeyTones(const fui::Interaction* drawn, const size_t count) const {
#if ORBITINK_UI_DENSITY_HIGH
  for (size_t i = 0; i < count; ++i) {
    if (drawn[i].action != ACTION_KEY) continue;
    const auto& r = drawn[i].rect;
    const int height = std::min<int>(r.height, keyboardRect().bottom() - r.y);
    OrbitInkUi::toneOutline(renderer, Rect{r.x, r.y, r.width, height}, kKeyRadius);
  }
#else
  (void)drawn;
  (void)count;
#endif
}

void KeyboardEntryActivity::drawR3OkKey(const fui::Interaction* drawn, const size_t count) {
  // R3 draws the confirm key in ink. The SDK styles keys by state only, so paint it over
  // its outline here, from the rectangle the keyboard registered for it.
  const fui::KeyboardLayout& layout = currentLayout();
  if (layout.rowCount == 0) return;
  const fui::KeyboardRow& last = layout.rows[layout.rowCount - 1];
  const fui::KeyboardKey* ok = nullptr;
  for (uint8_t i = 0; i < last.count; ++i) {
    if (last.keys[i].kind == fui::KeyKind::Ok) ok = &last.keys[i];
  }
  if (!ok) return;
  for (size_t i = 0; i < count; ++i) {
    if (drawn[i].action != ACTION_KEY || drawn[i].value != ok->value) continue;
    const auto& r = drawn[i].rect;
    // The registered rect can include the bottom row's extra hit band: use the visual height.
    const int height = std::min<int>(r.height, keyboardRect().bottom() - r.y);
    renderer.fillRoundedRect(r.x, r.y, r.width, height, kKeyRadius, Color::Black);
    // Centred like the SDK's own key labels, so it lines up with Space.
    const char* label = tr(STR_KEY_DONE);
    const int labelWidth = renderer.getTextWidth(fieldFont, label, EpdFontFamily::BOLD);
    renderer.drawText(fieldFont, r.x + (r.width - labelWidth) / 2,
                      r.y + (height - renderer.getLineHeight(fieldFont)) / 2, label, false, EpdFontFamily::BOLD);
    return;
  }
}

void KeyboardEntryActivity::onComplete(std::string text) {
  setResult(KeyboardResult{std::move(text)});
  finish();
}

void KeyboardEntryActivity::onCancel() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}
