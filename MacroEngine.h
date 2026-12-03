#pragma once
#include <cstddef>
#include <filesystem>
#include <string>
#include <unordered_set>
#include <vector>
#include <pl/Config.hpp>
#include "CommandMacroTypes.h"

namespace macro {

// Owns the persisted config (via pl::config::ConfigFile<T>) and the
// start-key + trigger-key gating logic. No drawing and no command sending:
// onKeyEvent() only returns the commands to send, and CommandMacroMod hands
// them to CommandSender.
class MacroEngine {
public:
    // path: typically getSelf().getConfigDir() / "config.json". Missing or broken
    // files are replaced with the defaults. Returns false only if reading/writing
    // the file failed - config() is still valid (defaults) in that case.
    bool load(const std::filesystem::path& configPath);
    void save();

    CommandMacroConfig& config() { return mConfigFile.value(); }
    const CommandMacroConfig& config() const { return mConfigFile.value(); }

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
    // Starts out holding the defaults with no file path (so config() is always
    // usable); load() replaces it with one that reads/writes the real file.
    pl::config::ConfigFile<CommandMacroConfig> mConfigFile{CommandMacroConfig{}, {}, {}};
    std::unordered_set<int> mHeld; // currently-held key codes, for edge detection
};

} // namespace macro
