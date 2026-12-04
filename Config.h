#pragma once

// Keep this header free of Android headers: the build compiles Config.cpp a second
// time ON THE BUILD MACHINE (see config_generator.cpp) to generate config.json and
// config.schema.json. Android-only things (AKEYCODE_* etc.) live in CommandMacroTypes.h.

#include <string>
#include <string_view>
#include <vector>

#include <pl/Config.hpp>

namespace macro {

struct MacroEntry {
  std::string command;
  int triggerKeyCode = 0;
  bool enabled = true;
};

struct ModConfig {
  int version = 1;
  int startKeyCode = 57;
  bool overlayEnabled = false;
  bool firstRunDone = false;
  float overlayX = 48.f;
  float overlayY = 140.f;
  int uiScalePercent = 240;
  bool cursorMode = true;
  std::vector<MacroEntry> macros;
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
    if (name == "firstRunDone")
      return {.title = "First run done", .readOnly = true};
    if (name == "overlayX")
      return {.title = "Editor X", .description = "Saved position of the editor panel."};
    if (name == "overlayY")
      return {.title = "Editor Y", .description = "Saved position of the editor panel."};
    if (name == "uiScalePercent")
      return {.title = "UI size (%)", .description = "Size of the editor panel (100-350)."};
    if (name == "cursorMode")
      return {.title = "Mouse cursor mode", .description = "Shows a cursor and blocks game camera/touch input while the editor is visible."};
    if (name == "macros")
      return {.title = "Macros", .description = "Up to 50 command macros."};
    return {};
  }
};
