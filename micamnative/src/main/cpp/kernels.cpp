#include "kernels.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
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
  // Horizontal sliding-window pass src -> tmp (edge-replicated, exact
  // integer sums identical to the naive O(n*r) formulation).
  const int win = 2 * radius + 1;
  for (int y = 0; y < h; ++y) {
    const uint8_t* row = rgba + static_cast<size_t>(y) * w * 4;
    uint8_t* orow = tmp.data() + static_cast<size_t>(y) * w * 4;
    int sr = 0, sg = 0, sb = 0;
    for (int dx = -radius; dx <= radius; ++dx) {
      const uint8_t* px = row + std::clamp(dx, 0, w - 1) * 4;
      sr += px[0]; sg += px[1]; sb += px[2];
    }
    for (int x = 0; x < w; ++x) {
      uint8_t* o = orow + x * 4;
      o[0] = static_cast<uint8_t>(sr / win);
      o[1] = static_cast<uint8_t>(sg / win);
      o[2] = static_cast<uint8_t>(sb / win);
      o[3] = row[x * 4 + 3];
      const uint8_t* sub = row + std::clamp(x - radius, 0, w - 1) * 4;
      const uint8_t* add = row + std::clamp(x + radius + 1, 0, w - 1) * 4;
      sr += add[0] - sub[0]; sg += add[1] - sub[1]; sb += add[2] - sub[2];
    }
  }
  // Vertical sliding-window pass tmp -> rgba.
  for (int x = 0; x < w; ++x) {
    int sr = 0, sg = 0, sb = 0;
    for (int dy = -radius; dy <= radius; ++dy) {
      const uint8_t* px = tmp.data() + (static_cast<size_t>(std::clamp(dy, 0, h - 1)) * w + x) * 4;
      sr += px[0]; sg += px[1]; sb += px[2];
    }
    for (int y = 0; y < h; ++y) {
      uint8_t* o = rgba + (static_cast<size_t>(y) * w + x) * 4;
      o[0] = static_cast<uint8_t>(sr / win);
      o[1] = static_cast<uint8_t>(sg / win);
      o[2] = static_cast<uint8_t>(sb / win);
      const uint8_t* sub = tmp.data() + (static_cast<size_t>(std::clamp(y - radius, 0, h - 1)) * w + x) * 4;
      const uint8_t* add = tmp.data() + (static_cast<size_t>(std::clamp(y + radius + 1, 0, h - 1)) * w + x) * 4;
      sr += add[0] - sub[0]; sg += add[1] - sub[1]; sb += add[2] - sub[2];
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
  const bool stretch = range >= 16;  // near-flat: don't crush to black
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* p = rgba + i * 4;
    int lum = luma(p[0], p[1], p[2]);
    int v = stretch ? clamp255((lum - mn) * 255 / range) : lum;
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

namespace micam_native {
// --- Remake additions (2026-12-15) ---

void yuvWatermarkBlend(uint8_t* dstY, int dstYStride,
                       uint8_t* dstU, int dstUStride,
                       uint8_t* dstV, int dstVStride,
                       const uint8_t* maskY, const uint8_t* maskU, const uint8_t* maskV,
                       int stride, int w, int h, uint8_t maskAlphaScale) {
  if (!dstY || !maskY || w <= 0 || h <= 0) return;
  auto blendPlane = [&](uint8_t* dst, int dstStride, const uint8_t* mask,
                        int pw, int ph) {
    if (!dst || !mask) return;
    for (int y = 0; y < ph; ++y) {
      for (int x = 0; x < pw; ++x) {
        const int a = (mask[y * stride + x] * maskAlphaScale) / 255;
        const int inv = 255 - a;
        uint8_t& d = dst[y * dstStride + x];
        d = static_cast<uint8_t>((mask[y * stride + x] * a + d * inv) / 255);
      }
    }
  };
  blendPlane(dstY, dstYStride, maskY, w, h);
  blendPlane(dstU, dstUStride, maskU, w / 2, h / 2);
  blendPlane(dstV, dstVStride, maskV, w / 2, h / 2);
}

void blurWithMixRgba(uint8_t* rgba, int w, int h, int radius,
                     uint8_t mixR, uint8_t mixG, uint8_t mixB, int mixRatio255, uint8_t alpha255) {
  if (!rgba || w <= 0 || h <= 0) return;
  boxBlurRgba(rgba, w, h, radius);
  const int mix = std::clamp(mixRatio255, 0, 255);
  const size_t pixels = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* p = rgba + i * 4;
    p[0] = static_cast<uint8_t>((mixR * mix + p[0] * (255 - mix)) / 255);
    p[1] = static_cast<uint8_t>((mixG * mix + p[1] * (255 - mix)) / 255);
    p[2] = static_cast<uint8_t>((mixB * mix + p[2] * (255 - mix)) / 255);
    p[3] = static_cast<uint8_t>((p[3] * alpha255) / 255);
  }
}

void applyLutRgba(uint8_t* rgba, int w, int h, const uint8_t* lut768) {
  if (!rgba || !lut768 || w <= 0 || h <= 0) return;
  const size_t pixels = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < pixels; ++i) {
    uint8_t* p = rgba + i * 4;
    p[0] = lut768[p[0]];
    p[1] = lut768[256 + p[1]];
    p[2] = lut768[512 + p[2]];
  }
}

bool scanDocumentQuad(const uint8_t* gray, int w, int h, int* outCorners8) {
  if (!gray || !outCorners8 || w <= 0 || h <= 0) return false;
  int mn = 255, mx = 0;
  const size_t n = static_cast<size_t>(w) * h;
  for (size_t i = 0; i < n; ++i) {
    mn = std::min(mn, (int)gray[i]);
    mx = std::max(mx, (int)gray[i]);
  }
  if (mx - mn < 40) return false;
  const int thr = (mn + mx) / 2;
  int tlx = w, tly = h, trx = 0, try_ = 0, brx = 0, bry = 0, blx = w, bly = 0;
  bool found = false;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      if (gray[static_cast<size_t>(y) * w + x] < thr) continue;
      found = true;
      if (x + y < tlx + tly) { tlx = x; tly = y; }
      if (x - y > trx - try_) { trx = x; try_ = y; }
      if (x + y > brx + bry) { brx = x; bry = y; }
      if (x - y < blx - bly) { blx = x; bly = y; }
    }
  }
  if (!found) return false;
  const long area2 = labs((long)(tlx * try_ - trx * tly) + (long)(trx * bry - brx * try_) +
                          (long)(brx * bly - blx * bry) + (long)(blx * tly - tlx * bly));
  if (area2 < (long)w * h / 10) return false;
  outCorners8[0] = tlx; outCorners8[1] = tly;
  outCorners8[2] = trx; outCorners8[3] = try_;
  outCorners8[4] = brx; outCorners8[5] = bry;
  outCorners8[6] = blx; outCorners8[7] = bly;
  return true;
}

void warpRgba(const uint8_t* rgba, int w, int h, const int* c,
              uint8_t* out, int outW, int outH) {
  if (!rgba || !c || !out || w <= 0 || h <= 0 || outW <= 1 || outH <= 1) return;
  const float x1 = c[0], y1 = c[1], x2 = c[2], y2 = c[3], x3 = c[4], y3 = c[5], x4 = c[6], y4 = c[7];
  for (int oy = 0; oy < outH; ++oy) {
    const float v = oy / (float)(outH - 1);
    for (int ox = 0; ox < outW; ++ox) {
      const float u = ox / (float)(outW - 1);
      const float topX = x1 + (x2 - x1) * u, topY = y1 + (y2 - y1) * u;
      const float botX = x4 + (x3 - x4) * u, botY = y4 + (y3 - y4) * u;
      const float leftX = x1 + (x4 - x1) * v, leftY = y1 + (y4 - y1) * v;
      const float rightX = x2 + (x3 - x2) * v, rightY = y2 + (y3 - y2) * v;
      const float bilX = (1 - u) * (1 - v) * x1 + u * (1 - v) * x2 + u * v * x3 + (1 - u) * v * x4;
      const float bilY = (1 - u) * (1 - v) * y1 + u * (1 - v) * y2 + u * v * y3 + (1 - u) * v * y4;
      float sx = (1 - v) * topX + v * botX + (1 - u) * leftX + u * rightX - bilX;
      float sy = (1 - v) * topY + v * botY + (1 - u) * leftY + u * rightY - bilY;
      const float fx = std::clamp(sx, 0.0f, (float)(w - 1));
      const float fy = std::clamp(sy, 0.0f, (float)(h - 1));
      const int ix = (int)fx, iy = (int)fy;
      const int ix1 = std::min(ix + 1, w - 1), iy1 = std::min(iy + 1, h - 1);
      const float dx = fx - ix, dy = fy - iy;
      const uint8_t* p00 = rgba + (static_cast<size_t>(iy) * w + ix) * 4;
      const uint8_t* p10 = rgba + (static_cast<size_t>(iy) * w + ix1) * 4;
      const uint8_t* p01 = rgba + (static_cast<size_t>(iy1) * w + ix) * 4;
      const uint8_t* p11 = rgba + (static_cast<size_t>(iy1) * w + ix1) * 4;
      uint8_t* d = out + (static_cast<size_t>(oy) * outW + ox) * 4;
      for (int cch = 0; cch < 4; ++cch) {
        const float top = p00[cch] * (1 - dx) + p10[cch] * dx;
        const float bot = p01[cch] * (1 - dx) + p11[cch] * dx;
        d[cch] = static_cast<uint8_t>(top * (1 - dy) + bot * dy + 0.5f);
      }
    }
  }
}

namespace {
inline bool isSkinPixel(int r, int g, int b) {
  return r > 95 && g > 40 && b > 20 && std::max({r, g, b}) - std::min({r, g, b}) > 15 &&
         abs(r - g) > 15 && r > g && r > b;
}
}  // namespace

void detectHandRgba(const uint8_t* rgba, int w, int h, int* out5) {
  if (!out5) return;
  out5[0] = 0; out5[1] = 0; out5[2] = 0; out5[3] = 0; out5[4] = 0;
  if (!rgba || w <= 0 || h <= 0) return;
  const size_t n = static_cast<size_t>(w) * h;
  std::vector<uint8_t> mask(n, 0);
  for (size_t i = 0; i < n; ++i) {
    const uint8_t* p = rgba + i * 4;
    mask[i] = isSkinPixel(p[0], p[1], p[2]) ? 1 : 0;
  }
  // Largest connected blob via iterative flood fill (4-connectivity),
  // sampled grid for speed on large frames (step 2 in each axis).
  const int step = (w * h > 200000) ? 2 : 1;
  std::vector<uint8_t> seen(n, 0);
  long bestArea = 0;
  int bestL = 0, bestT = 0, bestR = 0, bestB = 0;
  std::vector<int> stack;
  for (int sy0 = 0; sy0 < h; sy0 += step) {
    for (int sx0 = 0; sx0 < w; sx0 += step) {
      const size_t seed = static_cast<size_t>(sy0) * w + sx0;
      if (!mask[seed] || seen[seed]) continue;
      long area = 0;
      int l = sx0, t = sy0, r = sx0, b = sy0;
      stack.clear();
      stack.push_back((int)seed);
      seen[seed] = 1;
      while (!stack.empty()) {
        int cur = stack.back(); stack.pop_back();
        int cx = cur % w, cy = cur / w;
        ++area;
        l = std::min(l, cx); r = std::max(r, cx);
        t = std::min(t, cy); b = std::max(b, cy);
        const int nb[4] = {cur - 1, cur + 1, cur - w, cur + w};
        const int nxy[4][2] = {{cx - 1, cy}, {cx + 1, cy}, {cx, cy - 1}, {cx, cy + 1}};
        for (int k = 0; k < 4; ++k) {
          int nx = nxy[k][0], ny = nxy[k][1];
          if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
          size_t ni = static_cast<size_t>(ny) * w + nx;
          if (mask[ni] && !seen[ni]) {
            seen[ni] = 1;
            stack.push_back((int)ni);
          }
          (void)nb;
        }
      }
      area *= (long)step * step;  // approx full-res area
      if (area > bestArea) {
        bestArea = area; bestL = l; bestT = t; bestR = r; bestB = b;
      }
    }
  }
  const long frameArea = (long)w * h;
  const long bboxArea = (long)(bestR - bestL + 1) * (bestB - bestT + 1);
  if (bestArea < frameArea / 100 || bboxArea <= 0) return;  // <1% of frame
  const double solidity = (double)bestArea / (double)bboxArea;
  const double aspect = (double)(bestB - bestT + 1) / (double)(bestR - bestL + 1);
  if (solidity > 0.45 && aspect > 0.55) {  // palm-like blob heuristic
    // Finger count from the top contour profile inside the blob bbox:
    // heights[x] = blob vertical extent; peaks separated by valleys.
    const int bw = bestR - bestL + 1;
    std::vector<int> heights(bw, 0);
    int maxH = 0;
    for (int x = bestL; x <= bestR; ++x) {
      int top = bestB;
      for (int y = bestT; y <= bestB; ++y) {
        if (mask[static_cast<size_t>(y) * w + x]) { top = y; break; }
      }
      heights[x - bestL] = bestB - top;
      maxH = std::max(maxH, heights[x - bestL]);
    }
    int fingers = 0;
    if (maxH > 0) {
      const int hi = maxH * 2 / 3;
      const int lo = maxH / 3;
      bool armed = true;
      for (int i = 0; i < bw; ++i) {
        if (heights[i] >= hi && armed) {
          ++fingers;
          armed = false;
        } else if (heights[i] <= lo) {
          armed = true;
        }
      }
    }
    out5[0] = fingers > 0 ? std::min(fingers, 5) : 1;
    out5[1] = bestL; out5[2] = bestT; out5[3] = bestR; out5[4] = bestB;
  }
}


bool cropAndEnhanceRgba(uint8_t* rgba, int w, int h, int threshold,
                        uint8_t* out, int* outW, int* outH) {
  if (!rgba || !out || !outW || !outH || w <= 0 || h <= 0) return false;
  std::vector<uint8_t> gray(static_cast<size_t>(w) * h);
  for (size_t i = 0; i < gray.size(); ++i) {
    const uint8_t* px = rgba + i * 4;
    gray[i] = static_cast<uint8_t>(luma(px[0], px[1], px[2]));
  }
  int corners[8];
  if (!scanDocumentQuad(gray.data(), w, h, corners)) return false;
  auto dist = [](int x1, int y1, int x2, int y2) {
    return (int)std::lround(std::hypot((double)(x1 - x2), (double)(y1 - y2)));
  };
  const int ow = std::max({dist(corners[0], corners[1], corners[2], corners[3]),
                           dist(corners[6], corners[7], corners[4], corners[5]), 2});
  const int oh = std::max({dist(corners[0], corners[1], corners[6], corners[7]),
                           dist(corners[2], corners[3], corners[4], corners[5]), 2});
  warpRgba(rgba, w, h, corners, out, ow, oh);
  documentEnhanceRgba(out, ow, oh, threshold);
  *outW = ow;
  *outH = oh;
  return true;
}

int centerSquareCropRgba(const uint8_t* rgba, int w, int h, uint8_t* out) {
  if (!rgba || !out || w <= 0 || h <= 0) return 0;
  const int side = std::min(w, h);
  const int ox = (w - side) / 2;
  const int oy = (h - side) / 2;
  for (int y = 0; y < side; ++y) {
    std::memcpy(out + (size_t)y * side * 4,
                rgba + ((size_t)(oy + y) * w + ox) * 4,
                (size_t)side * 4);
  }
  return side;
}

}  // namespace micam_native
