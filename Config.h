#pragma once

// The mod's saved settings, as a plain aggregate.
//
// Keep this header free of Android headers: the build compiles Config.cpp a second
// time ON THE BUILD MACHINE (see config_generator.cpp) to generate the default
// config.json and config.schema.json that get packed into the .levipack.
// Android-only things (AKEYCODE_* etc.) live in CommandMacroTypes.h instead.

#include <string>
#include <string_view>
#include <vector>

#include <pl/Config.hpp>

namespace macro {

// One configurable command macro: a command string + the key that fires it
// (while the start key is held), like vanilla's Alt+key command macro.
struct MacroEntry {
    std::string command;    // e.g. "/give @s diamond 1" - sent exactly as typed
    int triggerKeyCode = 0; // Android AKEYCODE_* value, 0 = unbound
    bool enabled = true;    // lets the player disable a slot without deleting it
};

struct ModConfig {
    int version = 1;                // required by pl::config::ConfigFile; bump when the layout changes
    int startKeyCode = 57;          // the "start key". 57 = AKEYCODE_ALT_LEFT (checked in CommandMacroTypes.h)
    bool overlayEnabled = false;    // the ONE thing exposed in the in-game Mod Menu
    float overlayX = 48.f;          // remembered panel position (for dragging)
    float overlayY = 140.f;
    std::vector<MacroEntry> macros; // up to kMaxMacros (50) entries
};

nlohmann::json makeDefaultConfigJson();
nlohmann::json makeConfigSchemaJson();

} // namespace macro

template <> struct pl::config::Schema<macro::ModConfig> {
    static constexpr std::string_view title = "Command Macro Config";
    static constexpr std::string_view description = {};

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version")
            return {.title = "Version", .readOnly = true};
        if (name == "startKeyCode")
            return {.title = "Start key",
                    .description = "Android key code of the key that must be held (57 = Left Alt, 58 = Right Alt)."};
        if (name == "overlayEnabled")
            return {.title = "Show editor", .description = "Shows the draggable macro editor in game."};
        if (name == "overlayX")
            return {.title = "Editor X", .description = "Saved position of the editor panel."};
        if (name == "overlayY")
            return {.title = "Editor Y", .description = "Saved position of the editor panel."};
        if (name == "macros")
            return {.title = "Macros", .description = "Up to 50 command macros."};
        return {};
    }
};
