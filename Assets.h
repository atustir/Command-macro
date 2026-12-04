#pragma once
#include <string>

namespace macro::assets {

// registerAll() adds the names of failed registrations to *failed (comma separated).
bool registerAll(std::string* failed = nullptr);

// No filled-rect draw command exists: flat colours are 1x1 images stretched by Image commands.
inline constexpr const char* kPanelBg = "cmdmacro.px.panel_bg";
inline constexpr const char* kHeaderBg = "cmdmacro.px.header_bg";
inline constexpr const char* kRowBgA = "cmdmacro.px.row_bg_a";
inline constexpr const char* kRowBgB = "cmdmacro.px.row_bg_b";
inline constexpr const char* kKeyChip = "cmdmacro.px.key_chip";
inline constexpr const char* kKeyChipOn = "cmdmacro.px.key_chip_on";
inline constexpr const char* kAccent = "cmdmacro.px.accent";
inline constexpr const char* kDisabled = "cmdmacro.px.disabled";
inline constexpr const char* kDanger = "cmdmacro.px.danger";

inline constexpr const char* kFont = "cmdmacro.font.main";

} // namespace macro::assets
