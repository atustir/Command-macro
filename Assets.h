#pragma once

namespace macro::assets {

// The Mod Menu API's docs confirm DrawCommandType::Image (x, y, w, h,
// imageId) and DrawCommandType::Text (fontId), but no plain filled-rect
// command type. Stretching a registered 1x1 solid-color image over a rect
// via an Image draw command is a confirmed-API-only way to paint flat
// backgrounds/chips without guessing at an unconfirmed Rect command.
//
// Call registerAll() once, from CommandMacroMod::load().
bool registerAll();

inline constexpr const char* kPanelBg    = "cmdmacro.px.panel_bg";
inline constexpr const char* kHeaderBg   = "cmdmacro.px.header_bg";
inline constexpr const char* kRowBgA     = "cmdmacro.px.row_bg_a";
inline constexpr const char* kRowBgB     = "cmdmacro.px.row_bg_b";
inline constexpr const char* kKeyChip    = "cmdmacro.px.key_chip";
inline constexpr const char* kKeyChipOn  = "cmdmacro.px.key_chip_on";
inline constexpr const char* kAccent     = "cmdmacro.px.accent";
inline constexpr const char* kDisabled   = "cmdmacro.px.disabled";
inline constexpr const char* kDanger     = "cmdmacro.px.danger";

// Text draw commands use a TrueType font registered via registerFont(fontId,
// ttfData). The font is embedded at build time (see scripts/embed_font.py).
inline constexpr const char* kFont = "cmdmacro.font.main";

} // namespace macro::assets
