#pragma once
#include <cstdint>
#include <cstddef>

// Clean-room pixel kernels for MiCam-native replacements.
// Buffers are RGBA8888, row-major, w*h*4 bytes. All functions are pure
// (no JNI, no globals) so they are host-testable.
//
// Interface provenance (reversed from stock exports, see
// docs/REVERSED_INTERFACES.md): behaviours mirror the *observable*
// operations of libYuvWatermark, libmiuiblursdk, libDocumentProcess and
// libcolorfix_jni. No Xiaomi code or data is included.

namespace micam_native {

// Separable box blur, in place (two-pass via scratch given by caller temp
// buffer of same size; allocates internally if temp == nullptr).
void boxBlurRgba(uint8_t* rgba, int w, int h, int radius);

// Document enhancement: grayscale + contrast stretch (+ optional
// binarisation when threshold >= 0). Writes RGBA with alpha preserved.
void documentEnhanceRgba(uint8_t* rgba, int w, int h, int threshold);

// Colour filters. kind: 0=none 1=mono 2=sepia 3=vivid 4=cool 5=warm.
// Mirrors the math documented in camera-core ColorFilters.
void colorFixRgba(uint8_t* rgba, int w, int h, int kind);

// Alpha-composite an RGBA watermark mask over dst (same dimensions).
// maskAlphaScale 0..255 scales mask alpha; dst[i] = mask*α + dst*(1-α).
void watermarkBlendRgba(uint8_t* dst, const uint8_t* mask, int w, int h,
                        uint8_t maskAlphaScale);

}  // namespace micam_native

namespace micam_native {
// --- Remake additions (2026-12-15) ---

// YUV420 (I420 planar) watermark blend, mirroring stock merge semantics:
// alpha-composite mask planes over dst planes with per-plane strides.
void yuvWatermarkBlend(uint8_t* dstY, int dstYStride,
                       uint8_t* dstU, int dstUStride,
                       uint8_t* dstV, int dstVStride,
                       const uint8_t* maskY, const uint8_t* maskU, const uint8_t* maskV,
                       int stride, int w, int h, uint8_t maskAlphaScale);

// Blur with mix colour + alpha (BlurDrawable nAddMixColor/nSetAlpha equivalent):
// out = mixColor*mixRatio + blurred*(1-mixRatio), alpha scaled by alpha255/255.
void blurWithMixRgba(uint8_t* rgba, int w, int h, int radius,
                     uint8_t mixR, uint8_t mixG, uint8_t mixB, int mixRatio255, uint8_t alpha255);

// Apply a 256-entry per-channel LUT (768 bytes R,G,B tables) in place.
void applyLutRgba(uint8_t* rgba, int w, int h, const uint8_t* lut768);

// Document quad scan on grayscale (0..255): extreme-point corners.
// Returns false when no plausible quad; corners written tl,tr,br,bl (x,y pairs).
bool scanDocumentQuad(const uint8_t* gray, int w, int h, int* outCorners8);

// Coons-patch warp of an RGBA image by quad corners into out (outW*outH*4).
// Corners: tl,tr,br,bl (x,y). Sampling nearest with edge clamp.
void warpRgba(const uint8_t* rgba, int w, int h, const int* corners8,
              uint8_t* out, int outW, int outH);

// Clean-room hand detector (skin segmentation + largest blob):
// returns packed {count,left,top,right,bottom} via out[5]; count>=1 iff a
// palm-like blob (solidity/aspect heuristic) is present. Stock returns
// number + rect from the ArcSoft engine; this mirrors the output shape.
void detectHandRgba(const uint8_t* rgba, int w, int h, int* out5);

}  // namespace micam_native (remake additions)

namespace micam_native {
// Crop+enhance combined (nativeCropAndEnhanceBitmap equivalent):
// scan quad on luma, warp RGBA to quad bounding rect, enhance in place.
// Returns output width via outW (height via outH); writes into out buffer
// sized by caller (must hold w*h*4). Returns false when no quad found
// (caller falls back to plain enhance on the full frame).
bool cropAndEnhanceRgba(uint8_t* rgba, int w, int h, int threshold,
                        uint8_t* out, int* outW, int* outH);

// Centre-square crop (ShaderNativeUtil.getCenterSquareImage equivalent):
// copies the centred min(w,h) square into out (side*side*4). Returns side.
int centerSquareCropRgba(const uint8_t* rgba, int w, int h, uint8_t* out);
}  // namespace micam_native (crop additions)
