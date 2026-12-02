#include "MacroEngine.h"

namespace macro {

void MacroEngine::load(const std::filesystem::path& configPath) {
    // The tutorial and the camera-overhaul example both load/create a typed
    // config through pl::config::ConfigFile<T>; the exact factory name
    // wasn't visible in what I could fetch, so this is the one call to
    // double check against <pl/Config.hpp> - everything downstream only
    // needs mConfigFile->value() to work, which the docs example confirms.
    mConfigFile = std::make_unique<pl::config::ConfigFile<CommandMacroConfig>>(configPath);
}

void MacroEngine::save() {
    if (mConfigFile) mConfigFile->save();
}

std::vector<std::string> MacroEngine::onKeyEvent(int keyCode, bool isDown) {
    const bool wasDown = mHeld.count(keyCode) != 0;
    if (isDown) {
        mHeld.insert(keyCode);
    } else {
        mHeld.erase(keyCode);
    }

    std::vector<std::string> toDispatch;

    if (keyCode == config().startKeyCode) {
        return toDispatch; // the start key itself never does anything on its own
    }
    if (!isDown || wasDown) {
        return toDispatch; // only act on a fresh key-down; ignore releases/OS key-repeat
    }
    if (!isStartKeyHeld()) {
        return toDispatch; // mirrors vanilla: trigger without the start key held -> nothing
    }

    for (auto& m : config().macros) {
        if (m.enabled && m.triggerKeyCode != 0 && m.triggerKeyCode == keyCode) {
            toDispatch.push_back(m.command);
        }
    }
    return toDispatch;
}

bool MacroEngine::addMacro() {
    if (config().macros.size() >= static_cast<size_t>(kMaxMacros)) return false;
    config().macros.push_back(MacroEntry{});
    save();
    return true;
}

void MacroEngine::removeMacro(size_t index) {
    auto& macros = config().macros;
    if (index >= macros.size()) return;
    macros.erase(macros.begin() + static_cast<long>(index));
    save();
}

} // namespace macro
