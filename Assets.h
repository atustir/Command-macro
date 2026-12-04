#pragma once
#include <string>

namespace macro::assets {

bool registerAll(std::string* failed = nullptr);

inline constexpr const char* kPanelBg = "cmdmacro.px.panel_bg";
inline constexpr const char* kHeaderBg = "cmdmacro.px.header_bg";
inline constexpr const char* kRowBgA = "cmdmacro.px.row_bg_a";
inline constexpr const char* kRowBgB = "cmdmacro.px.row_bg_b";
inline constexpr const char* kKeyChip = "cmdmacro.px.key_chip";
inline constexpr const char* kKeyChipOn = "cmdmacro.px.key_chip_on";
inline constexpr const char* kAccent = "cmdmacro.px.accent";
inline constexpr const char* kDisabled = "cmdmacro.px.disabled";
inline constexpr const char* kDanger = "cmdmacro.px.danger";
inline constexpr const char* kEditBox = "cmdmacro.px.edit_box";
inline constexpr const char* kEditActive = "cmdmacro.px.edit_active";
inline constexpr const char* kCursor = "cmdmacro.img.cursor";

inline constexpr const char* kFont = "cmdmacro.font.main";

inline constexpr float kCursorW = 12.f;
inline constexpr float kCursorH = 19.f;

} // namespace macro::assets
