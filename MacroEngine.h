#pragma once
#include <cstddef>
#include <filesystem>
#include <memory>
#include <unordered_set>
#include <pl/Config.hpp>
#include "CommandMacroTypes.h"

namespace macro {

// Owns the persisted config (via pl::config::ConfigFile<T>, confirmed by
// https://levimc.org/LeviLamina/developer_guides/android/api/config/ and by
// the official tutorial) and the start-key + trigger-key gating logic.
// No drawing, no raw command dispatch - see CommandMacroMod::dispatchCommand
// for that (the one piece that still needs a real engine hook).
class MacroEngine {
public:
    // path: typically getSelf().getConfigDir() / "config.json".
    void load(const std::filesystem::path& configPath);
    void save();

    CommandMacroConfig& config() { return mConfigFile->value(); }
    const CommandMacroConfig& config() const { return mConfigFile->value(); }

    // Feed every raw key event here, UNLESS the overlay is currently
    // capturing a new keybind (see MacroOverlay::isCapturingKey()).
    // Returns a command string to dispatch, or empty if nothing fired.
    // (Returning the command rather than dispatching it here keeps this
    // class free of any real-engine call - see CommandMacroMod::onKeyEvent.)
    std::vector<std::string> onKeyEvent(int keyCode, bool isDown);

    bool isStartKeyHeld() const { return mHeld.count(config().startKeyCode) != 0; }

    bool addMacro();   // false if already at kMaxMacros
    void removeMacro(size_t index);

private:
    // ConfigFile<T>'s exact factory call isn't confirmed from the docs
    // (only that you access the loaded value via ->value()) - see
    // README_INTEGRATION.md. Everything else in this class only touches
    // config() above, so a fix here is the only place it propagates from.
    std::unique_ptr<pl::config::ConfigFile<CommandMacroConfig>> mConfigFile;
    std::unordered_set<int> mHeld; // currently-held key codes, for edge detection
};

} // namespace macro
