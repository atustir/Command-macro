#pragma once
#include <string>
#include <vector>
#include <android/keycodes.h>
#include <nlohmann/json.hpp>

namespace macro {

// Hard cap requested by the user: at most 50 macro slots.
inline constexpr int kMaxMacros = 50;

// The single Mod Menu module id this mod registers (used for ModuleBuilder,
// unregisterModule(), and as the moduleId passed to submitDrawCommands()).
inline constexpr const char* kModuleId = "command_macro.main";

// One configurable command macro: a command string + the key that fires it
// (while the start key is held), matching vanilla's Alt+key command macro.
struct MacroEntry {
    std::string command;      // e.g. "/give @s diamond 1" - sent exactly as typed
    int triggerKeyCode = 0;   // Android AKEYCODE_* value, 0 = unbound
    bool enabled = true;      // lets the player disable a slot without deleting it

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(MacroEntry, command, triggerKeyCode, enabled)
};

// Plain struct config, following the template's ModConfig convention
// (see src/mod/Config.h in levilauncher-android-mod-template) - loaded and
// saved through pl::config::ConfigFile<CommandMacroConfig>.
struct CommandMacroConfig {
    int startKeyCode = AKEYCODE_ALT_LEFT; // user-rebindable "start key", defaults to Alt
    bool overlayEnabled = false;          // the ONE thing exposed in the in-game Mod Menu
    float overlayX = 48.f;                // remembered panel position (for dragging)
    float overlayY = 140.f;
    std::vector<MacroEntry> macros;       // up to kMaxMacros entries

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(CommandMacroConfig, startKeyCode, overlayEnabled,
                                    overlayX, overlayY, macros)
};

} // namespace macro
