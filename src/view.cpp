#include "view.h"

namespace {

// Zeichenfläche, die nichts zeichnet, sondern je Bereich eine Prüfsumme
// (FNV-1a) über alle gesetzten Pixel bildet. Weisse Fläche des Hintergrunds
// zählt nicht; was darauf gezeichnet wird, schon.
class HashCanvas : public Adafruit_GFX {
 public:
  explicit HashCanvas(const View &v) : Adafruit_GFX(240, 416), view(v) {
    for (auto &h : hash) h = 2166136261u;
  }
  void drawPixel(int16_t x, int16_t y, uint16_t color) override {
    if (x < 0 || x >= 240 || y < 0 || y >= 416) return;
    uint8_t r = 0;
    while (r + 1 < view.regionCount && y >= view.regions[r + 1].y) r++;
    mix(r, static_cast<uint32_t>(x) | (static_cast<uint32_t>(y) << 9) |
               (static_cast<uint32_t>(color) << 16));
  }
  void fillScreen(uint16_t) override {}
  uint32_t hash[VIEW_MAX_REGIONS];

 private:
  const View &view;
  void mix(uint8_t r, uint32_t v) {
    for (uint8_t i = 0; i < 4; i++) {
      hash[r] ^= (v >> (8 * i)) & 0xFF;
      hash[r] *= 16777619u;
    }
  }
};

}  // namespace

void viewHashes(const View &v, uint32_t out[VIEW_MAX_REGIONS]) {
  HashCanvas c(v);
  v.draw(c, v.data);
  for (uint8_t r = 0; r < VIEW_MAX_REGIONS; r++) out[r] = r < v.regionCount ? c.hash[r] : 0;
}
