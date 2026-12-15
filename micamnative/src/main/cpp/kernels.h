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
