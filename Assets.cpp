#include "Assets.h"
#include <array>
#include <fstream>
#include <vector>
#include <pl/ModMenu.hpp>
#include "FontData.h" // generated at build time by scripts/embed_font.py

namespace macro::assets {

namespace {

bool registerSolidPixel(const char* id, unsigned char r, unsigned char g,
                         unsigned char b, unsigned char a) {
    std::vector<unsigned char> rgba = {r, g, b, a}; // 1x1, 4 bytes = width*height*4
    return pl::modmenu::registerImage(id, rgba, 1, 1);
}

} // namespace

bool registerAll() {
    bool ok = true;
    ok &= registerSolidPixel(kPanelBg,   0x20, 0x22, 0x25, 0xE0);
    ok &= registerSolidPixel(kHeaderBg,  0x2D, 0x7D, 0xD2, 0xFF);
    ok &= registerSolidPixel(kRowBgA,    0x2A, 0x2C, 0x30, 0xFF);
    ok &= registerSolidPixel(kRowBgB,    0x23, 0x24, 0x27, 0xFF);
    ok &= registerSolidPixel(kKeyChip,   0x3A, 0x3D, 0x42, 0xFF);
    ok &= registerSolidPixel(kKeyChipOn, 0xE0, 0xA5, 0x00, 0xFF);
    ok &= registerSolidPixel(kAccent,    0x2D, 0x7D, 0xD2, 0xFF);
    ok &= registerSolidPixel(kDisabled,  0x5A, 0x23, 0x23, 0xFF);
    ok &= registerSolidPixel(kDanger,    0xCC, 0x3B, 0x3B, 0xFF);

    // Font for every DrawCommandType::Text command. The .ttf is embedded into the
    // library at build time (resources/IBMPlexMono-Regular.ttf, SIL OFL 1.1).
    std::vector<unsigned char> ttf(kFontData, kFontData + kFontDataSize);
    ok &= pl::modmenu::registerFont(kFont, ttf);

    return ok;
}

} // namespace macro::assets
