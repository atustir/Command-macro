#pragma once
#include <cstddef>
#include <string>
#include <pl/Input.hpp>
#include "MacroEngine.h"

namespace macro {

// The custom, toggleable, draggable editor, drawn via
// pl::modmenu::submitDrawCommands() against kModuleId's HUD overlay -
// confirmed real at
// https://levimc.org/LeviLamina/developer_guides/android/api/mod_menu/ -
// so it survives opening a chest/inventory/etc. exactly like any other
// mod's HUD overlay. Rebuilt and resubmitted on every state change rather
// than once per frame, since submitDrawCommands() replaces a static list
// rather than being driven by a frame callback.
class MacroOverlay {
public:
    explicit MacroOverlay(MacroEngine& engine) : mEngine(engine) {}

    // Call once after config is loaded, and again whenever overlayEnabled
    // flips, to push the current (or an empty, to hide it) draw list.
    void rebuildAndSubmit();

    // Call from CommandMacroMod's pl::input::registerTouchCallback.
    bool onTouch(const pl::input::TouchEvent& e);

    bool isCapturingKey() const { return mCapture != Capture::None; }
    // Call instead of MacroEngine::onKeyEvent() while isCapturingKey() is true.
    void captureKey(int keyCode);

    // Call from CommandMacroMod's pl::input::registerTextInputCallback,
    // after pl::input::showKeyboard() was used to start editing a command.
    bool isAwaitingText() const { return mPendingTextMacroIndex != SIZE_MAX; }
    void onTextCommitted(const std::string& text);

private:
    enum class Capture { None, StartKey, MacroTrigger };

    MacroEngine& mEngine;

    // Panel drag state.
    bool mDragging = false;
    float mDragDX = 0.f, mDragDY = 0.f;

    // Body scroll state.
    bool mScrolling = false;
    float mScrollTouchStartY = 0.f;
    float mScrollStartOffset = 0.f;
    float mScrollOffset = 0.f;

    Capture mCapture = Capture::None;
    size_t mCaptureMacroIndex = 0;
    size_t mPendingTextMacroIndex = SIZE_MAX;

    // Layout constants, all in screen pixels.
    static constexpr float kPanelWidth = 320.f;
    static constexpr float kHeaderH = 32.f;
    static constexpr float kRowH = 56.f;
    static constexpr float kFooterH = 36.f;
    static constexpr float kVisibleBodyH = 360.f;

    float panelHeight() const;
    size_t rowAt(float bodyLocalY) const; // index of the row under a body-local y, or SIZE_MAX
};

} // namespace macro
