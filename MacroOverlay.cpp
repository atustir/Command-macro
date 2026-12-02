#include "MacroOverlay.h"
#include <algorithm>
#include <pl/ModMenu.hpp>
#include "Assets.h"

namespace macro {

namespace {
// Standard Android MotionEvent action codes (AMOTION_EVENT_ACTION_*) - these
// are a stable Android NDK constant, not a Preloader-specific guess.
constexpr int kActionDown = 0;
constexpr int kActionUp = 1;
constexpr int kActionMove = 2;
constexpr int kActionCancel = 3;

using pl::modmenu::DrawCommand;
using pl::modmenu::DrawCommandType;

DrawCommand imageRect(float x, float y, float w, float h, const char* imageId) {
    DrawCommand c{};
    c.type = DrawCommandType::Image;
    c.x = x; c.y = y; c.w = w; c.h = h;
    c.imageId = imageId;
    return c;
}

// Text field names beyond fontId are not confirmed from the docs excerpt I
// could fetch (only ".fontId" is documented) - check DrawCommand's actual
// members in <pl/ModMenu.hpp> if this doesn't compile as-is.
DrawCommand text(float x, float y, const std::string& str) {
    DrawCommand c{};
    c.type = DrawCommandType::Text;
    c.x = x; c.y = y;
    c.fontId = assets::kFont;
    c.text = str;
    return c;
}

// Fixed widths instead of a measured-text width, since no measureText-style
// call was confirmed in the docs.
constexpr float kKeyChipW = 70.f;
constexpr float kToggleChipW = 50.f;
constexpr float kRemoveBtnW = 28.f;
constexpr float kChipH = 20.f;

std::string keyName(int keyCode); // defined below, same table as before

} // namespace

float MacroOverlay::panelHeight() const {
    return kHeaderH + kVisibleBodyH + kFooterH;
}

void MacroOverlay::rebuildAndSubmit() {
    auto& cfg = mEngine.config();

    if (!cfg.overlayEnabled) {
        pl::modmenu::submitDrawCommands(kModuleId, {});
        return;
    }

    const float px = cfg.overlayX, py = cfg.overlayY, pw = kPanelWidth, ph = panelHeight();
    std::vector<DrawCommand> cmds;

    // Panel background + header.
    cmds.push_back(imageRect(px, py, pw, ph, assets::kPanelBg));
    cmds.push_back(imageRect(px, py, pw, kHeaderH, assets::kHeaderBg));
    cmds.push_back(text(px + 10.f, py + 8.f, "Command Macro"));

    std::string startLabel = "Start: " + keyName(cfg.startKeyCode);
    float startX = px + pw - kKeyChipW - 10.f;
    cmds.push_back(imageRect(startX, py + 5.f, kKeyChipW, kChipH,
                              mCapture == Capture::StartKey ? assets::kKeyChipOn : assets::kKeyChip));
    cmds.push_back(text(startX + 6.f, py + 8.f, startLabel));

    // Body rows (scrollable).
    float bodyY = py + kHeaderH;
    float y = bodyY - mScrollOffset;
    for (size_t i = 0; i < cfg.macros.size(); ++i) {
        if (y + kRowH >= bodyY && y <= bodyY + kVisibleBodyH) {
            auto& m = cfg.macros[i];
            cmds.push_back(imageRect(px, y, pw, kRowH, (i % 2 == 0) ? assets::kRowBgA : assets::kRowBgB));
            cmds.push_back(text(px + 10.f, y + 6.f, m.command.empty() ? "(tap to set command)" : m.command));

            float keyX = px + 10.f, keyY = y + 26.f;
            bool listening = (mCapture == Capture::MacroTrigger && mCaptureMacroIndex == i);
            cmds.push_back(imageRect(keyX, keyY, kKeyChipW, kChipH,
                                      listening ? assets::kKeyChipOn : assets::kKeyChip));
            cmds.push_back(text(keyX + 6.f, keyY + 3.f, keyName(m.triggerKeyCode)));

            float toggleX = keyX + kKeyChipW + 10.f;
            cmds.push_back(imageRect(toggleX, keyY, kToggleChipW, kChipH,
                                      m.enabled ? assets::kAccent : assets::kDisabled));
            cmds.push_back(text(toggleX + 8.f, keyY + 3.f, m.enabled ? "ON" : "OFF"));

            float removeX = px + kPanelWidth - kRemoveBtnW - 10.f;
            cmds.push_back(imageRect(removeX, keyY, kRemoveBtnW, kChipH, assets::kDanger));
            cmds.push_back(text(removeX + 9.f, keyY + 3.f, "X"));
        }
        y += kRowH;
    }
    if (cfg.macros.empty()) {
        cmds.push_back(text(px + 12.f, bodyY + 16.f, "No macros yet - add one below."));
    }

    // Footer: add button.
    float footerY = py + kHeaderH + kVisibleBodyH;
    bool atCap = cfg.macros.size() >= static_cast<size_t>(kMaxMacros);
    cmds.push_back(imageRect(px, footerY, pw, kFooterH, atCap ? assets::kDisabled : assets::kAccent));
    std::string addLabel = atCap
        ? ("Max " + std::to_string(kMaxMacros) + " reached")
        : ("+ Add Macro  (" + std::to_string(cfg.macros.size()) + "/" + std::to_string(kMaxMacros) + ")");
    cmds.push_back(text(px + 12.f, footerY + 9.f, addLabel));

    pl::modmenu::submitDrawCommands(kModuleId, cmds);
}

size_t MacroOverlay::rowAt(float bodyLocalY) const {
    if (bodyLocalY < 0.f) return SIZE_MAX;
    size_t idx = static_cast<size_t>(bodyLocalY / kRowH);
    return idx < mEngine.config().macros.size() ? idx : SIZE_MAX;
}

void MacroOverlay::captureKey(int keyCode) {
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

void MacroOverlay::onTextCommitted(const std::string& text) {
    if (mPendingTextMacroIndex == SIZE_MAX) return;
    auto& macros = mEngine.config().macros;
    if (mPendingTextMacroIndex < macros.size()) {
        macros[mPendingTextMacroIndex].command = text;
        mEngine.save();
    }
    mPendingTextMacroIndex = SIZE_MAX;
    rebuildAndSubmit();
}

bool MacroOverlay::onTouch(const pl::input::TouchEvent& e) {
    auto& cfg = mEngine.config();
    if (!cfg.overlayEnabled) return false;

    const float px = cfg.overlayX, py = cfg.overlayY, pw = kPanelWidth, ph = panelHeight();
    const bool inPanel = e.x >= px && e.x <= px + pw && e.y >= py && e.y <= py + ph;

    if (e.action == kActionDown) {
        if (!inPanel) return false; // let touches outside the panel reach the game normally

        const float localX = e.x - px, localY = e.y - py;

        if (localY <= kHeaderH) {
            float startX = pw - kKeyChipW - 10.f;
            if (localX >= startX) {
                mCapture = Capture::StartKey;
            } else {
                mDragging = true;
                mDragDX = e.x - px;
                mDragDY = e.y - py;
            }
            rebuildAndSubmit();
            return true;
        }

        if (localY >= kHeaderH + kVisibleBodyH) {
            mEngine.addMacro();
            rebuildAndSubmit();
            return true;
        }

        float bodyLocalY = localY - kHeaderH + mScrollOffset;
        size_t idx = rowAt(bodyLocalY);
        if (idx != SIZE_MAX) {
            float rowLocalY = bodyLocalY - static_cast<float>(idx) * kRowH;

            if (rowLocalY < 22.f) {
                mPendingTextMacroIndex = idx;
                pl::input::showKeyboard();
                return true;
            }

            float keyX0 = 10.f, keyX1 = keyX0 + kKeyChipW;
            float toggleX0 = keyX1 + 10.f, toggleX1 = toggleX0 + kToggleChipW;
            float removeX0 = kPanelWidth - kRemoveBtnW - 10.f, removeX1 = removeX0 + kRemoveBtnW;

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

        mScrolling = true;
        mScrollTouchStartY = e.y;
        mScrollStartOffset = mScrollOffset;
        return true;
    }

    if (e.action == kActionMove) {
        if (mDragging) {
            cfg.overlayX = e.x - mDragDX;
            cfg.overlayY = e.y - mDragDY;
            // No getHudSurfaceSize() clamp applied here for brevity - call
            // pl::modmenu::getHudSurfaceSize() and std::clamp against it if
            // the panel should be kept fully on-screen.
            rebuildAndSubmit();
            return true;
        }
        if (mScrolling) {
            float delta = mScrollTouchStartY - e.y;
            float contentH = static_cast<float>(cfg.macros.size()) * kRowH;
            float maxScroll = std::max(0.f, contentH - kVisibleBodyH);
            mScrollOffset = std::clamp(mScrollStartOffset + delta, 0.f, maxScroll);
            rebuildAndSubmit();
            return true;
        }
        return inPanel;
    }

    if (e.action == kActionUp || e.action == kActionCancel) {
        bool wasActive = mDragging || mScrolling;
        if (mDragging) mEngine.save(); // persist the new panel position
        mDragging = false;
        mScrolling = false;
        return wasActive || inPanel;
    }

    return false;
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
