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

constexpr int kSolidSize = 16;

constexpr Pixel kPixels[] = {
    {kPanelBg, 0x18, 0x1A, 0x1D, 0xF0},
    {kHeaderBg, 0x2D, 0x7D, 0xD2, 0xFF},
    {kRowBgA, 0x2A, 0x2C, 0x30, 0xFF},
    {kRowBgB, 0x23, 0x24, 0x27, 0xFF},
    {kKeyChip, 0x3A, 0x3D, 0x42, 0xFF},
    {kKeyChipOn, 0xE0, 0xA5, 0x00, 0xFF},
    {kAccent, 0x2D, 0x7D, 0xD2, 0xFF},
    {kDisabled, 0x5A, 0x23, 0x23, 0xFF},
    {kDanger, 0xCC, 0x3B, 0x3B, 0xFF},
    {kEditBox, 0x12, 0x13, 0x15, 0xFF},
    {kEditActive, 0x1F, 0x4E, 0x80, 0xFF},
};

bool registerSolid(const Pixel& p) {
  auto premul = [&p](unsigned char c) { return static_cast<unsigned char>((c * p.a + 127) / 255); };
  std::vector<unsigned char> rgba(static_cast<size_t>(kSolidSize) * kSolidSize * 4);
  for (size_t i = 0; i < rgba.size(); i += 4) {
    rgba[i] = premul(p.r); rgba[i + 1] = premul(p.g); rgba[i + 2] = premul(p.b); rgba[i + 3] = p.a;
  }
  return pl::modmenu::registerImage(p.id, rgba, kSolidSize, kSolidSize);
}

bool registerCursor() {
  const int w = 12, h = 19;
  std::vector<unsigned char> rgba(static_cast<size_t>(w) * h * 4, 0);
  auto inside = [&](int x, int y) { return y >= 0 && y <= 17 && x >= 0 && x < w && x <= (y * 6) / 10; };
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      if (!inside(x, y)) continue;
      const bool edge = !inside(x - 1, y) || !inside(x + 1, y) || !inside(x, y - 1) || !inside(x, y + 1);
      const unsigned char v = edge ? 0x00 : 0xFF;
      unsigned char* px = &rgba[(static_cast<size_t>(y) * w + x) * 4];
      px[0] = v; px[1] = v; px[2] = v; px[3] = 0xFF;
    }
  }
  return pl::modmenu::registerImage(kCursor, rgba, w, h);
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
  for (const Pixel& p : kPixels) track(registerSolid(p), p.id, ok, failed);
  track(registerCursor(), kCursor, ok, failed);

  std::vector<unsigned char> ttf(kFontData, kFontData + kFontDataSize);
  track(pl::modmenu::registerFont(kFont, ttf), kFont, ok, failed);
  return ok;
}

} // namespace macro::assets
