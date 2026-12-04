#include "MacroOverlay.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>
#include <pl/ModMenu.hpp>
#include "Assets.h"

namespace macro {

namespace {
constexpr int kActionDown = 0;
constexpr int kActionUp = 1;
constexpr int kActionMove = 2;
constexpr int kActionCancel = 3;

constexpr unsigned int kTextColor = 0xFFFFFFFFu;
constexpr float kBaseText = 13.f;
constexpr float kGlyphW = 0.6f;
constexpr size_t kMaxCommandLen = 256;

using pl::modmenu::DrawCommand;
using pl::modmenu::DrawCommandType;

DrawCommand imageRect(float x, float y, float w, float h, const char* imageId) {
  DrawCommand c{};
  c.type = DrawCommandType::Image;
  c.x = x; c.y = y; c.w = w; c.h = h;
  c.imageId = imageId;
  c.color = kTextColor;
  return c;
}

DrawCommand textCmd(float x, float y, const std::string& str, float size) {
  DrawCommand c{};
  c.type = DrawCommandType::Text;
  c.x = x; c.y = y;
  c.color = kTextColor;
  c.size = size;
  c.fontId = assets::kFont;
  c.text = str;
  return c;
}

bool hit(float x, float y, float rx, float ry, float rw, float rh) {
  return x >= rx && x <= rx + rw && y >= ry && y <= ry + rh;
}

std::string fitText(const std::string& str, float maxW, float size, bool tail) {
  size_t maxChars = static_cast<size_t>(std::max(2.f, maxW / (size * kGlyphW)));
  if (str.size() <= maxChars) return str;
  if (tail) {
    size_t start = str.size() - maxChars;
    while (start < str.size() && (static_cast<unsigned char>(str[start]) & 0xC0) == 0x80) ++start;
    return str.substr(start);
  }
  size_t n = maxChars > 3 ? maxChars - 3 : 1;
  while (n > 0 && (static_cast<unsigned char>(str[n]) & 0xC0) == 0x80) --n;
  return str.substr(0, n) + "...";
}

std::string keyName(int keyCode);

unsigned int fallbackChar(int keyCode, bool shift) {
  if (keyCode >= AKEYCODE_A && keyCode <= AKEYCODE_Z)
    return static_cast<unsigned int>((shift ? 'A' : 'a') + (keyCode - AKEYCODE_A));
  if (keyCode >= AKEYCODE_0 && keyCode <= AKEYCODE_9) {
    static const char kShifted[] = ")!@#$%^&*(";
    int d = keyCode - AKEYCODE_0;
    return static_cast<unsigned int>(shift ? kShifted[d] : '0' + d);
  }
  switch (keyCode) {
    case AKEYCODE_SPACE: return ' ';
    case AKEYCODE_SLASH: return shift ? '?' : '/';
    case AKEYCODE_PERIOD: return shift ? '>' : '.';
    case AKEYCODE_COMMA: return shift ? '<' : ',';
    case AKEYCODE_MINUS: return shift ? '_' : '-';
    case AKEYCODE_EQUALS: return shift ? '+' : '=';
    case AKEYCODE_SEMICOLON: return shift ? ':' : ';';
    case AKEYCODE_APOSTROPHE: return shift ? '"' : '\'';
    case AKEYCODE_BACKSLASH: return shift ? '|' : '\\';
    case AKEYCODE_LEFT_BRACKET: return shift ? '{' : '[';
    case AKEYCODE_RIGHT_BRACKET: return shift ? '}' : ']';
    case AKEYCODE_GRAVE: return shift ? '~' : '`';
    default: return 0;
  }
}
} // namespace

long long MacroOverlay::nowMs() const {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch()).count();
}

MacroOverlay::Layout MacroOverlay::layout() const {
  const int pct = std::clamp(mEngine.config().uiScalePercent, 100, 350);
  const float s = static_cast<float>(pct) / 100.f;
  Layout l{};
  l.s = s;
  l.pw = 360.f * s;
  l.headerH = 38.f * s;
  l.rowH = 64.f * s;
  l.footerH = 40.f * s;
  l.bodyH = 192.f * s;
  l.chipH = 24.f * s;
  l.text = kBaseText * s;
  l.pad = 8.f * s;
  return l;
}

MacroOverlay::HeaderChips MacroOverlay::headerChips(const Layout& l, float px, float py) const {
  auto chipW = [&](size_t chars) { return static_cast<float>(chars) * l.text * kGlyphW + 12.f * l.s; };
  const float gap = 6.f * l.s;
  const float y = py + (l.headerH - l.chipH) * 0.5f;
  HeaderChips h;
  float x = px + l.pw - l.pad;
  const size_t startChars = 6 + keyName(mEngine.config().startKeyCode).size();
  h.start = {x - chipW(startChars), y, chipW(startChars), l.chipH}; x = h.start.x - gap;
  h.mouse = {x - chipW(5), y, chipW(5), l.chipH}; x = h.mouse.x - gap;
  h.plus = {x - chipW(2), y, chipW(2), l.chipH}; x = h.plus.x - gap;
  h.minus = {x - chipW(2), y, chipW(2), l.chipH};
  return h;
}

void MacroOverlay::rebuildAndSubmit() {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  mLastSubmitMs = nowMs();
  auto& cfg = mEngine.config();

  if (!cfg.overlayEnabled) {
    pl::modmenu::submitDrawCommands(kModuleId, {});
    return;
  }

  const Layout l = layout();
  const float px = cfg.overlayX, py = cfg.overlayY, pw = l.pw;
  const float ph = l.panelH();
  std::vector<DrawCommand> cmds;
  auto text = [&](float x, float y, const std::string& s) { cmds.push_back(textCmd(x, y, s, l.text)); };
  auto textInBox = [&](float x, float boxY, float boxH, const std::string& s) {
    text(x, boxY + (boxH - l.text) * 0.5f - 1.f * l.s, s);
  };

  cmds.push_back(imageRect(px, py, pw, ph, assets::kPanelBg));

  const float bodyY = py + l.headerH;
  float y = bodyY - mScrollOffset;
  const float editW = pw - 2.f * l.pad;
  const float editH = 28.f * l.s;
  const float chipY0 = 34.f * l.s;
  const float keyW = 78.f * l.s, toggleW = 54.f * l.s, removeW = 32.f * l.s;

  for (size_t i = 0; i < cfg.macros.size(); ++i) {
    if (y + l.rowH >= bodyY && y <= bodyY + l.bodyH) {
      auto& m = cfg.macros[i];
      const bool editing = (mEditIndex == i);
      cmds.push_back(imageRect(px, y, pw, l.rowH, (i % 2 == 0) ? assets::kRowBgA : assets::kRowBgB));
      cmds.push_back(imageRect(px + l.pad, y + 5.f * l.s, editW, editH,
                               editing ? assets::kEditActive : assets::kEditBox));
      std::string shown;
      if (editing) shown = fitText(mEditBuf + "_", editW - 2.f * l.pad, l.text, true);
      else shown = m.command.empty() ? "(tap here to type a command)"
                                     : fitText(m.command, editW - 2.f * l.pad, l.text, false);
      textInBox(px + 2.f * l.pad, y + 5.f * l.s, editH, shown);

      const float keyY = y + chipY0;
      const bool listening = (mCapture == Capture::MacroTrigger && mCaptureMacroIndex == i);
      cmds.push_back(imageRect(px + l.pad, keyY, keyW, l.chipH, listening ? assets::kKeyChipOn : assets::kKeyChip));
      textInBox(px + l.pad + 6.f * l.s, keyY, l.chipH, listening ? "press key" : keyName(m.triggerKeyCode));

      const float toggleX = px + l.pad + keyW + l.pad;
      cmds.push_back(imageRect(toggleX, keyY, toggleW, l.chipH, m.enabled ? assets::kAccent : assets::kDisabled));
      textInBox(toggleX + 8.f * l.s, keyY, l.chipH, m.enabled ? "ON" : "OFF");

      const float removeX = px + pw - removeW - l.pad;
      cmds.push_back(imageRect(removeX, keyY, removeW, l.chipH, assets::kDanger));
      textInBox(removeX + 10.f * l.s, keyY, l.chipH, "X");
    }
    y += l.rowH;
  }
  if (cfg.macros.empty()) text(px + l.pad, bodyY + l.pad * 2.f, "No macros yet - add one below.");

  cmds.push_back(imageRect(px, py, pw, l.headerH, assets::kHeaderBg));
  textInBox(px + l.pad, py, l.headerH, "Command Macro");
  const HeaderChips hc = headerChips(l, px, py);
  auto chip = [&](const Rect& r, const char* img, const std::string& label) {
    cmds.push_back(imageRect(r.x, r.y, r.w, r.h, img));
    textInBox(r.x + 6.f * l.s, r.y, r.h, label);
  };
  chip(hc.minus, assets::kKeyChip, "A-");
  chip(hc.plus, assets::kKeyChip, "A+");
  chip(hc.mouse, cfg.cursorMode ? assets::kAccent : assets::kDisabled, "MOUSE");
  chip(hc.start, mCapture == Capture::StartKey ? assets::kKeyChipOn : assets::kKeyChip,
       "Start:" + keyName(cfg.startKeyCode));

  const float footerY = py + l.headerH + l.bodyH;
  const bool atCap = cfg.macros.size() >= static_cast<size_t>(kMaxMacros);
  cmds.push_back(imageRect(px, footerY, pw, l.footerH, atCap ? assets::kDisabled : assets::kAccent));
  const std::string addLabel = atCap
      ? ("Max " + std::to_string(kMaxMacros) + " reached")
      : ("+ Add Macro (" + std::to_string(cfg.macros.size()) + "/" + std::to_string(kMaxMacros) + ")");
  textInBox(px + l.pad * 1.5f, footerY, l.footerH, addLabel);

  if (cfg.cursorMode) {
    const float cx = mHavePointer ? mCursorX : px + pw * 0.5f;
    const float cy = mHavePointer ? mCursorY : py + ph * 0.5f;
    const float k = std::max(1.6f, l.s * 1.2f);
    cmds.push_back(imageRect(cx, cy, assets::kCursorW * k, assets::kCursorH * k, assets::kCursor));
  }

  pl::modmenu::submitDrawCommands(kModuleId, cmds);
}

void MacroOverlay::captureKey(int keyCode) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  auto& cfg = mEngine.config();
  if (mCapture == Capture::StartKey) {
    cfg.startKeyCode = keyCode;
  } else if (mCapture == Capture::MacroTrigger && mCaptureMacroIndex < cfg.macros.size()) {
    cfg.macros[mCaptureMacroIndex].triggerKeyCode = keyCode;
  }
  mCapture = Capture::None;
  mEngine.save();
  rebuildAndSubmit();
}

void MacroOverlay::startEdit(size_t index) {
  auto& macros = mEngine.config().macros;
  if (index >= macros.size()) return;
  if (mEditIndex != SIZE_MAX && mEditIndex != index) finishEdit(true);
  mEditIndex = index;
  mEditBuf = macros[index].command;
  mCapture = Capture::None;
  pl::input::showKeyboard();
}

void MacroOverlay::finishEdit(bool commit) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  if (mEditIndex == SIZE_MAX) return;
  auto& macros = mEngine.config().macros;
  if (commit && mEditIndex < macros.size()) {
    macros[mEditIndex].command = mEditBuf;
    mEngine.save();
  }
  mEditIndex = SIZE_MAX;
  mEditBuf.clear();
  pl::input::hideKeyboard();
  rebuildAndSubmit();
}

void MacroOverlay::appendUtf8(unsigned int cp) {
  if (mEditBuf.size() + 4 > kMaxCommandLen) return;
  if (cp < 0x80) {
    mEditBuf += static_cast<char>(cp);
  } else if (cp < 0x800) {
    mEditBuf += static_cast<char>(0xC0 | (cp >> 6));
    mEditBuf += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    mEditBuf += static_cast<char>(0xE0 | (cp >> 12));
    mEditBuf += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    mEditBuf += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    mEditBuf += static_cast<char>(0xF0 | (cp >> 18));
    mEditBuf += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    mEditBuf += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    mEditBuf += static_cast<char>(0x80 | (cp & 0x3F));
  }
}

void MacroOverlay::popUtf8() {
  while (!mEditBuf.empty()) {
    unsigned char c = static_cast<unsigned char>(mEditBuf.back());
    mEditBuf.pop_back();
    if ((c & 0xC0) != 0x80) break;
  }
}

bool MacroOverlay::onEditKey(const pl::input::KeyEvent& e) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  if (mEditIndex == SIZE_MAX) return false;

  if (e.keyCode == AKEYCODE_SHIFT_LEFT || e.keyCode == AKEYCODE_SHIFT_RIGHT) {
    mShift = e.isKeyDown;
    return true;
  }
  if (!e.isKeyDown) return true;

  switch (e.keyCode) {
    case AKEYCODE_ENTER:
    case AKEYCODE_NUMPAD_ENTER:
      finishEdit(true);
      return true;
    case AKEYCODE_ESCAPE:
      finishEdit(false);
      return true;
    case AKEYCODE_DEL:
      popUtf8();
      rebuildAndSubmit();
      return true;
    case AKEYCODE_ALT_LEFT: case AKEYCODE_ALT_RIGHT:
    case AKEYCODE_CTRL_LEFT: case AKEYCODE_CTRL_RIGHT:
    case AKEYCODE_META_LEFT: case AKEYCODE_META_RIGHT:
      return true;
    default: break;
  }

  unsigned int ch = e.unicodeChar >= 32 && e.unicodeChar != 127 ? e.unicodeChar : fallbackChar(e.keyCode, mShift);
  if (ch != 0) {
    appendUtf8(ch);
    mLastKeyCharMs = nowMs();
    rebuildAndSubmit();
  }
  return true;
}

void MacroOverlay::onTextInput(const std::string& text) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  if (mEditIndex == SIZE_MAX) return;
  if (nowMs() - mLastKeyCharMs < 250) return;
  mEditBuf = text.size() > kMaxCommandLen ? text.substr(0, kMaxCommandLen) : text;
  rebuildAndSubmit();
}

bool MacroOverlay::handlePointer(int action, float x, float y) {
  auto& cfg = mEngine.config();
  const Layout l = layout();
  const float px = cfg.overlayX, py = cfg.overlayY, pw = l.pw, ph = l.panelH();
  const bool inPanel = hit(x, y, px, py, pw, ph);

  if (action == kActionDown) {
    if (!inPanel) {
      if (mEditIndex != SIZE_MAX) finishEdit(true);
      if (mCapture != Capture::None) { mCapture = Capture::None; rebuildAndSubmit(); }
      return false;
    }

    const float localX = x - px, localY = y - py;

    if (localY <= l.headerH) {
      if (mEditIndex != SIZE_MAX) finishEdit(true);
      const HeaderChips hc = headerChips(l, px, py);
      if (hit(x, y, hc.minus.x, hc.minus.y, hc.minus.w, hc.minus.h)) {
        cfg.uiScalePercent = std::clamp(cfg.uiScalePercent - 20, 100, 350);
        mEngine.save();
      } else if (hit(x, y, hc.plus.x, hc.plus.y, hc.plus.w, hc.plus.h)) {
        cfg.uiScalePercent = std::clamp(cfg.uiScalePercent + 20, 100, 350);
        mEngine.save();
      } else if (hit(x, y, hc.mouse.x, hc.mouse.y, hc.mouse.w, hc.mouse.h)) {
        cfg.cursorMode = !cfg.cursorMode;
        mEngine.save();
      } else if (hit(x, y, hc.start.x, hc.start.y, hc.start.w, hc.start.h)) {
        mCapture = Capture::StartKey;
      } else {
        mDragging = true;
        mDragDX = x - px;
        mDragDY = y - py;
      }
      rebuildAndSubmit();
      return true;
    }

    if (localY >= l.headerH + l.bodyH) {
      if (mEditIndex != SIZE_MAX) finishEdit(true);
      mEngine.addMacro();
      rebuildAndSubmit();
      return true;
    }

    const float bodyLocalY = localY - l.headerH + mScrollOffset;
    const size_t idx = bodyLocalY < 0.f ? SIZE_MAX : static_cast<size_t>(bodyLocalY / l.rowH);
    if (idx < cfg.macros.size()) {
      const float rowLocalY = bodyLocalY - static_cast<float>(idx) * l.rowH;

      if (rowLocalY < 34.f * l.s) {
        startEdit(idx);
        rebuildAndSubmit();
        return true;
      }

      if (mEditIndex != SIZE_MAX) finishEdit(true);

      const float keyW = 78.f * l.s, toggleW = 54.f * l.s, removeW = 32.f * l.s;
      const float keyX0 = l.pad, keyX1 = keyX0 + keyW;
      const float toggleX0 = keyX1 + l.pad, toggleX1 = toggleX0 + toggleW;
      const float removeX0 = pw - removeW - l.pad, removeX1 = removeX0 + removeW;

      if (localX >= keyX0 && localX <= keyX1) {
        mCapture = Capture::MacroTrigger;
        mCaptureMacroIndex = idx;
      } else if (localX >= toggleX0 && localX <= toggleX1) {
        cfg.macros[idx].enabled = !cfg.macros[idx].enabled;
        mEngine.save();
      } else if (localX >= removeX0 && localX <= removeX1) {
        mEngine.removeMacro(idx);
      }
      rebuildAndSubmit();
      return true;
    }

    if (mEditIndex != SIZE_MAX) finishEdit(true);
    mScrolling = true;
    mScrollTouchStartY = y;
    mScrollStartOffset = mScrollOffset;
    return true;
  }

  if (action == kActionMove) {
    if (mDragging) {
      cfg.overlayX = std::max(0.f, x - mDragDX);
      cfg.overlayY = std::max(0.f, y - mDragDY);
      rebuildAndSubmit();
      return true;
    }
    if (mScrolling) {
      const float delta = mScrollTouchStartY - y;
      const float contentH = static_cast<float>(cfg.macros.size()) * l.rowH;
      const float maxScroll = std::max(0.f, contentH - l.bodyH);
      mScrollOffset = std::clamp(mScrollStartOffset + delta, 0.f, maxScroll);
      rebuildAndSubmit();
      return true;
    }
    return inPanel;
  }

  if (action == kActionUp || action == kActionCancel) {
    const bool wasActive = mDragging || mScrolling;
    if (mDragging) mEngine.save();
    mDragging = false;
    mScrolling = false;
    return wasActive || inPanel;
  }

  return false;
}

bool MacroOverlay::onTouch(const pl::input::TouchEvent& e) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  auto& cfg = mEngine.config();
  if (!cfg.overlayEnabled) return false;

  if (e.action == kActionDown) mLastTouchDownMs = nowMs();
  if (cfg.cursorMode) {
    mHavePointer = true;
    mCursorX = e.x;
    mCursorY = e.y;
  }

  const long long before = mLastSubmitMs;
  const bool consumed = handlePointer(e.action, e.x, e.y);

  if (cfg.cursorMode) {
    if (mLastSubmitMs == before && nowMs() - mLastSubmitMs >= 16) rebuildAndSubmit();
    return true;
  }
  return consumed;
}

bool MacroOverlay::onMouseButton(int, bool isDown) {
  std::lock_guard<std::recursive_mutex> lk(mMu);
  auto& cfg = mEngine.config();
  if (!cfg.overlayEnabled || !cfg.cursorMode) return false;
  if (mHavePointer && nowMs() - mLastTouchDownMs > 150) {
    handlePointer(isDown ? kActionDown : kActionUp, mCursorX, mCursorY);
    rebuildAndSubmit();
  }
  return true;
}

namespace {
std::string keyName(int keyCode) {
  switch (keyCode) {
    case 0: return "Unbound";
    case AKEYCODE_ALT_LEFT: return "ALT";
    case AKEYCODE_ALT_RIGHT: return "ALT(R)";
    case AKEYCODE_SHIFT_LEFT: return "SHIFT";
    case AKEYCODE_SHIFT_RIGHT: return "SHIFT(R)";
    case AKEYCODE_CTRL_LEFT: return "CTRL";
    case AKEYCODE_CTRL_RIGHT: return "CTRL(R)";
    case AKEYCODE_SPACE: return "SPACE";
    case AKEYCODE_ENTER: return "ENTER";
    case AKEYCODE_TAB: return "TAB";
    case AKEYCODE_ESCAPE: return "ESC";
    case AKEYCODE_DEL: return "BKSP";
    default: break;
  }
  if (keyCode >= AKEYCODE_A && keyCode <= AKEYCODE_Z)
    return std::string(1, char('A' + (keyCode - AKEYCODE_A)));
  if (keyCode >= AKEYCODE_0 && keyCode <= AKEYCODE_9)
    return std::string(1, char('0' + (keyCode - AKEYCODE_0)));
  if (keyCode >= AKEYCODE_F1 && keyCode <= AKEYCODE_F12)
    return "F" + std::to_string(1 + (keyCode - AKEYCODE_F1));
  return "KEY_" + std::to_string(keyCode);
}
} // namespace

} // namespace macro
