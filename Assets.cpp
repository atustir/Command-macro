#include "Assets.h"
#include <string>
#include <vector>
#include <pl/ModMenu.hpp>
#include "FontData.h"

namespace macro::assets {

namespace {

struct Pixel {
  const char* id;
  unsigned char r, g, b, a;
};

constexpr Pixel kPixels[] = {
    {kPanelBg, 0x20, 0x22, 0x25, 0xE0},
    {kHeaderBg, 0x2D, 0x7D, 0xD2, 0xFF},
    {kRowBgA, 0x2A, 0x2C, 0x30, 0xFF},
    {kRowBgB, 0x23, 0x24, 0x27, 0xFF},
    {kKeyChip, 0x3A, 0x3D, 0x42, 0xFF},
    {kKeyChipOn, 0xE0, 0xA5, 0x00, 0xFF},
    {kAccent, 0x2D, 0x7D, 0xD2, 0xFF},
    {kDisabled, 0x5A, 0x23, 0x23, 0xFF},
    {kDanger, 0xCC, 0x3B, 0x3B, 0xFF},
};

// The launcher expects premultiplied RGBA.
bool registerSolidPixel(const Pixel& p) {
  auto premul = [&p](unsigned char c) { return static_cast<unsigned char>((c * p.a + 127) / 255); };
  std::vector<unsigned char> rgba = {premul(p.r), premul(p.g), premul(p.b), p.a};
  return pl::modmenu::registerImage(p.id, rgba, 1, 1);
}

void track(bool ok, const char* id, bool& all, std::string* failed) {
  if (ok) return;
  all = false;
  if (failed) {
    if (!failed->empty()) *failed += ",";
    *failed += id;
  }
}

} // namespace

bool registerAll(std::string* failed) {
  bool ok = true;
  for (const Pixel& p : kPixels) track(registerSolidPixel(p), p.id, ok, failed);

  std::vector<unsigned char> ttf(kFontData, kFontData + kFontDataSize);
  track(pl::modmenu::registerFont(kFont, ttf), kFont, ok, failed);
  return ok;
}

} // namespace macro::assets
