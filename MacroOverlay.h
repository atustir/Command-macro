#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <pl/Input.hpp>
#include "MacroEngine.h"

namespace macro {

class MacroOverlay {
public:
    explicit MacroOverlay(MacroEngine& engine) : mEngine(engine) {}

    void rebuildAndSubmit();
    bool onTouch(const pl::input::TouchEvent& e);
    bool onMouseButton(int button, bool isDown);

    bool isCapturingKey() const { return mCapture != Capture::None; }
    void captureKey(int keyCode);

    bool isEditing() const { return mEditIndex != SIZE_MAX; }
    bool onEditKey(const pl::input::KeyEvent& e);
    void onTextInput(const std::string& text);
    void finishEdit(bool commit);

private:
    enum class Capture { None, StartKey, MacroTrigger };

    struct Rect { float x = 0, y = 0, w = 0, h = 0; };
    struct Layout {
        float s, pw, headerH, rowH, footerH, bodyH, chipH, text, pad;
        float panelH() const { return headerH + bodyH + footerH; }
    };
    struct HeaderChips { Rect minus, plus, mouse, start; };

    Layout layout() const;
    HeaderChips headerChips(const Layout& l, float px, float py) const;
    bool handlePointer(int action, float x, float y);
    void startEdit(size_t index);
    void appendUtf8(unsigned int cp);
    void popUtf8();
    long long nowMs() const;

    MacroEngine& mEngine;
    mutable std::recursive_mutex mMu;

    bool mDragging = false;
    float mDragDX = 0.f, mDragDY = 0.f;
    bool mScrolling = false;
    float mScrollTouchStartY = 0.f, mScrollStartOffset = 0.f, mScrollOffset = 0.f;

    Capture mCapture = Capture::None;
    size_t mCaptureMacroIndex = 0;

    size_t mEditIndex = SIZE_MAX;
    std::string mEditBuf;
    bool mShift = false;
    long long mLastKeyCharMs = 0;

    bool mHavePointer = false;
    float mCursorX = 0.f, mCursorY = 0.f;
    long long mLastTouchDownMs = 0;
    long long mLastSubmitMs = 0;
};

} // namespace macro
