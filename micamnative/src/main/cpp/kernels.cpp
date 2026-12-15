#include "kernels.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace micam_native {

namespace {
inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
inline int luma(int r, int g, int b) {
  return (299 * r + 587 * g + 114 * b + 500) / 1000;
}
}  // namespace

void boxBlurRgba(uint8_t* rgba, int w, int h, int radius) {
  if (!rgba || w <= 0 || h <= 0 || radius <= 0) return;
  const size_t n = static_cast<size_t>(w) * h * 4;
  std::vector<uint8_t> tmp(n);
  // Horizontal pass src -> tmp
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      int sr = 0, sg = 0, sb = 0, cnt = 0;
      for (int dx = -radius; dx <= radius; ++dx) {
        int sx = std::clamp(x + dx, 0, w - 1);
        const uint8_t* p = rgba + (static_cast<size_t>(y) * w + sx) * 4;
        sr += p[0]; sg += p[1]; sb += p[2]; ++cnt;
      }
      uint8_t* o = tmp.data() + (static_cast<size_t>(y) * w + x) * 4;
      o[0] = static_cast<uint8_t>(sr / cnt);
      o[1] = static_cast<uint8_t>(sg / cnt);
      o[2] = static_cast<uint8_t>(sb / cnt);
      o[3] = rgba[(static_cast<size_t>(y) * w + x) * 4 + 3];
    }
  }
  // Vertical pass tmp -> rgba
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      int sr = 0, sg = 0, sb = 0, cnt = 0;
      for (int dy = -radius; dy <= radius; ++dy) {
        int sy = std::clamp(y + dy, 0, h - 1);
        const uint8_t* p = tmp.data() + (static_cast<size_t>(sy) * w + x) * 4;
        sr += p[0]; sg += p[1]; sb += p[2]; ++cnt;
      }
      uint8_t* o = rgba + (static_cast<size_t>(y) * w + x) * 4;
      o[0] = static_cast<uint8_t>(sr / cnt);
      o[1] = static_cast<uint8_t>(sg / cnt);
      o[2] = static_cast<uint8_t>(sb / cnt);
    }
  }
}

void documentEnhanceRgba(uint8_t* rgba, int w, int h, int threshold) {
  if (!rgba || w <= 0 || h <= 0) return;
  const size_t pixels = static_cast<size_t>(w) * h;
  int mn = 255, mx = 0;
  for (size_t i = 0; i < pixels; ++i) {
    const uint8_t* p = rgba + i * 4;
    int lum = luma(p[0], p[1], p[2]);
    mn = std::min(mn, lum);
    mx = std::max(mx, lum);
  }
  const int range = std::max(1, mx - mn);
  const int thr = std::clamp(threshold, 0, 255);
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* p = rgba + i * 4;
    int lum = luma(p[0], p[1], p[2]);
    int v = clamp255((lum - mn) * 255 / range);
    if (threshold >= 0) v = v >= thr ? 255 : 0;
    p[0] = p[1] = p[2] = static_cast<uint8_t>(v);
  }
}

void colorFixRgba(uint8_t* rgba, int w, int h, int kind) {
  if (!rgba || w <= 0 || h <= 0 || kind == 0) return;
  const size_t pixels = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* p = rgba + i * 4;
    int r = p[0], g = p[1], b = p[2];
    switch (kind) {
      case 1: {  // mono
        int lum = luma(r, g, b);
        r = g = b = lum;
        break;
      }
      case 2: {  // sepia
        int tr = clamp255((393 * r + 769 * g + 189 * b) / 1000);
        int tg = clamp255((349 * r + 686 * g + 168 * b) / 1000);
        int tb = clamp255((272 * r + 534 * g + 131 * b) / 1000);
        r = tr; g = tg; b = tb;
        break;
      }
      case 3: {  // vivid (+35% saturation around luma)
        int lum = luma(r, g, b);
        r = clamp255(static_cast<int>(lum + (r - lum) * 1.35f));
        g = clamp255(static_cast<int>(lum + (g - lum) * 1.35f));
        b = clamp255(static_cast<int>(lum + (b - lum) * 1.35f));
        break;
      }
      case 4:  // cool
        r = clamp255(static_cast<int>(r * 0.88f));
        b = clamp255(static_cast<int>(b * 1.12f));
        break;
      case 5:  // warm
        r = clamp255(static_cast<int>(r * 1.12f));
        b = clamp255(static_cast<int>(b * 0.82f));
        break;
      default:
        break;
    }
    p[0] = static_cast<uint8_t>(r);
    p[1] = static_cast<uint8_t>(g);
    p[2] = static_cast<uint8_t>(b);
  }
}

void watermarkBlendRgba(uint8_t* dst, const uint8_t* mask, int w, int h,
                        uint8_t maskAlphaScale) {
  if (!dst || !mask || w <= 0 || h <= 0) return;
  const size_t pixels = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* d = dst + i * 4;
    const uint8_t* m = mask + i * 4;
    const int a = (m[3] * maskAlphaScale) / 255;  // effective alpha 0..255
    const int inv = 255 - a;
    d[0] = static_cast<uint8_t>((m[0] * a + d[0] * inv) / 255);
    d[1] = static_cast<uint8_t>((m[1] * a + d[1] * inv) / 255);
    d[2] = static_cast<uint8_t>((m[2] * a + d[2] * inv) / 255);
  }
}

}  // namespace micam_native
