#pragma once
#include <pl/Mod.hpp>
#include "MacroEngine.h"
#include "MacroOverlay.h"

namespace macro {

// Lifecycle entry point, shaped exactly like the confirmed Mod API pattern:
// https://levimc.org/LeviLamina/developer_guides/android/api/mod/
class CommandMacroMod {
public:
    static CommandMacroMod& instance();

    CommandMacroMod();

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();
    bool unload();

private:
    void onKeyEvent(int keyCode, bool isDown);

    ll::mod::NativeMod& mSelf;
    MacroEngine mEngine;
    MacroOverlay mOverlay{mEngine};
};

} // namespace macro
