#pragma once
#include <string>
#include <vector>
#include <android/keycodes.h>
#include "Config.h" // MacroEntry + ModConfig (the saved settings)

namespace macro {

// Hard cap requested by the user: at most 50 macro slots.
inline constexpr int kMaxMacros = 50;

// The single Mod Menu module id this mod registers (used for ModuleBuilder,
// unregisterModule(), and as the moduleId passed to submitDrawCommands()).
inline constexpr const char* kModuleId = "command_macro.main";

// The saved settings. Defined in Config.h (kept free of Android headers so the
// build can also compile it on the build machine); the rest of the mod calls it
// CommandMacroConfig.
using CommandMacroConfig = ModConfig;

// Config.h hard-codes the default start key as a plain number; make sure that is
// still Left Alt in the Android headers the mod is actually built against.
static_assert(AKEYCODE_ALT_LEFT == 57, "ModConfig::startKeyCode default must be AKEYCODE_ALT_LEFT");

} // namespace macro
