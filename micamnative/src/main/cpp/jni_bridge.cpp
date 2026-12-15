#include <jni.h>
#include <functional>
#include <cstring>
#include <vector>
#include "kernels.h"

// JNI bridge for org.micam.lisa.nativelib.NativeKernels.
// Buffers are RGBA8888 ByteArrays (w*h*4). In-place ops return the same
// array for chaining; Java falls back to pure-Kotlin kernels when the
// native library cannot be loaded.

namespace {

jbyteArray applyInPlace(JNIEnv* env, jbyteArray pixels, int w, int h,
                        const std::function<void(uint8_t*, int, int)>& op) {
  if (pixels == nullptr || w <= 0 || h <= 0) return pixels;
  const jsize len = env->GetArrayLength(pixels);
  if (len < w * h * 4) return pixels;
  uint8_t* buf = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(pixels, nullptr));
  if (buf == nullptr) return pixels;
  op(buf, w, h);
  env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(buf), 0);
  return pixels;
}

}  // namespace

extern "C" {

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeBoxBlur(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jint radius) {
  return applyInPlace(env, pixels, w, h,
                      [radius](uint8_t* b, int ww, int hh) {
                        micam_native::boxBlurRgba(b, ww, hh, radius);
                      });
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeDocument(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jint threshold) {
  return applyInPlace(env, pixels, w, h,
                      [threshold](uint8_t* b, int ww, int hh) {
                        micam_native::documentEnhanceRgba(b, ww, hh, threshold);
                      });
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeColorFix(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jint kind) {
  return applyInPlace(env, pixels, w, h,
                      [kind](uint8_t* b, int ww, int hh) {
                        micam_native::colorFixRgba(b, ww, hh, kind);
                      });
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeWatermarkBlend(
    JNIEnv* env, jclass, jbyteArray dst, jbyteArray mask, jint w, jint h,
    jint alphaScale) {
  if (dst == nullptr || mask == nullptr || w <= 0 || h <= 0) return dst;
  const jsize need = w * h * 4;
  if (env->GetArrayLength(dst) < need || env->GetArrayLength(mask) < need) return dst;
  uint8_t* d = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(dst, nullptr));
  uint8_t* m = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(mask, nullptr));
  if (d != nullptr && m != nullptr) {
    micam_native::watermarkBlendRgba(d, m, w, h,
                                     static_cast<uint8_t>(alphaScale < 0 ? 0 : (alphaScale > 255 ? 255 : alphaScale)));
  }
  if (m != nullptr) env->ReleaseByteArrayElements(mask, reinterpret_cast<jbyte*>(m), JNI_ABORT);
  if (d != nullptr) env->ReleaseByteArrayElements(dst, reinterpret_cast<jbyte*>(d), 0);
  return dst;
}

}  // extern "C"

// --- Remake additions (2026-12-15): YUV watermark, mix blur, LUT, doc scan/warp, hand detect ---

extern "C" {

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeYuvWatermark(
    JNIEnv* env, jclass,
    jbyteArray dstY, jint yStride, jbyteArray dstU, jint uStride,
    jbyteArray dstV, jint vStride, jbyteArray maskY, jbyteArray maskU,
    jbyteArray maskV, jint stride, jint w, jint h, jint alphaScale) {
  if (!dstY || !dstU || !dstV || !maskY || !maskU || !maskV || w <= 0 || h <= 0) return dstY;
  auto pin = [&](jbyteArray a) {
    return reinterpret_cast<uint8_t*>(env->GetByteArrayElements(a, nullptr));
  };
  uint8_t* dy = pin(dstY); uint8_t* du = pin(dstU); uint8_t* dv = pin(dstV);
  uint8_t* my = pin(maskY); uint8_t* mu = pin(maskU); uint8_t* mv = pin(maskV);
  if (dy && du && dv && my && mu && mv) {
    micam_native::yuvWatermarkBlend(dy, yStride, du, uStride, dv, vStride,
                                    my, mu, mv, stride, w, h,
                                    static_cast<uint8_t>(alphaScale < 0 ? 0 : (alphaScale > 255 ? 255 : alphaScale)));
  }
  if (my) env->ReleaseByteArrayElements(maskY, reinterpret_cast<jbyte*>(my), JNI_ABORT);
  if (mu) env->ReleaseByteArrayElements(maskU, reinterpret_cast<jbyte*>(mu), JNI_ABORT);
  if (mv) env->ReleaseByteArrayElements(maskV, reinterpret_cast<jbyte*>(mv), JNI_ABORT);
  if (dy) env->ReleaseByteArrayElements(dstY, reinterpret_cast<jbyte*>(dy), 0);
  if (du) env->ReleaseByteArrayElements(dstU, reinterpret_cast<jbyte*>(du), 0);
  if (dv) env->ReleaseByteArrayElements(dstV, reinterpret_cast<jbyte*>(dv), 0);
  return dstY;
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeBlurWithMix(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jint radius,
    jint mixR, jint mixG, jint mixB, jint mixRatio255, jint alpha255) {
  return applyInPlace(env, pixels, w, h,
                      [radius, mixR, mixG, mixB, mixRatio255, alpha255](uint8_t* b, int ww, int hh) {
                        micam_native::blurWithMixRgba(b, ww, hh, radius,
                            static_cast<uint8_t>(mixR), static_cast<uint8_t>(mixG),
                            static_cast<uint8_t>(mixB), mixRatio255,
                            static_cast<uint8_t>(alpha255));
                      });
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeApplyLut(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jbyteArray lut768) {
  if (pixels == nullptr || lut768 == nullptr || env->GetArrayLength(lut768) < 768) return pixels;
  uint8_t* lut = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(lut768, nullptr));
  jbyteArray out = applyInPlace(env, pixels, w, h, [lut](uint8_t* b, int ww, int hh) {
    micam_native::applyLutRgba(b, ww, hh, lut);
  });
  if (lut) env->ReleaseByteArrayElements(lut768, reinterpret_cast<jbyte*>(lut), JNI_ABORT);
  return out;
}

JNIEXPORT jintArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeScanDocument(
    JNIEnv* env, jclass, jbyteArray gray, jint w, jint h) {
  jintArray out = env->NewIntArray(8);
  if (gray == nullptr || w <= 0 || h <= 0) return out;
  if (env->GetArrayLength(gray) < w * h) return out;
  uint8_t* g = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(gray, nullptr));
  int corners[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  bool ok = g && micam_native::scanDocumentQuad(g, w, h, corners);
  if (g) env->ReleaseByteArrayElements(gray, reinterpret_cast<jbyte*>(g), JNI_ABORT);
  if (ok) env->SetIntArrayRegion(out, 0, 8, corners);
  return out;
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeWarpDocument(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jintArray corners8, jint outW, jint outH) {
  if (pixels == nullptr || corners8 == nullptr || outW <= 1 || outH <= 1) return pixels;
  jint corners[8] = {0};
  env->GetIntArrayRegion(corners8, 0, 8, corners);
  jbyteArray out = env->NewByteArray(outW * outH * 4);
  if (out == nullptr) return pixels;
  uint8_t* src = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(pixels, nullptr));
  uint8_t* dst = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(out, nullptr));
  if (src && dst) micam_native::warpRgba(src, w, h, corners, dst, outW, outH);
  if (src) env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(src), JNI_ABORT);
  if (dst) env->ReleaseByteArrayElements(out, reinterpret_cast<jbyte*>(dst), 0);
  return out;
}

JNIEXPORT jintArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeDetectHand(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h) {
  jintArray out = env->NewIntArray(5);
  int result[5] = {0, 0, 0, 0, 0};
  if (pixels != nullptr && w > 0 && h > 0 && env->GetArrayLength(pixels) >= w * h * 4) {
    uint8_t* buf = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(pixels, nullptr));
    if (buf) {
      micam_native::detectHandRgba(buf, w, h, result);
      env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(buf), JNI_ABORT);
    }
  }
  env->SetIntArrayRegion(out, 0, 5, result);
  return out;
}

}  // extern "C"

extern "C" {

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeCropAndEnhance(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h, jint threshold) {
  // Output format: [outW int32 LE][outH int32 LE][RGBA...]
  if (pixels == nullptr || w <= 0 || h <= 0) return pixels;
  uint8_t* src = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(pixels, nullptr));
  if (src == nullptr) return pixels;
  std::vector<uint8_t> tmp(static_cast<size_t>(w) * h * 4);
  int ow = w, oh = h;
  bool ok = micam_native::cropAndEnhanceRgba(src, w, h, threshold, tmp.data(), &ow, &oh);
  jbyteArray out;
  if (ok) {
    out = env->NewByteArray(8 + ow * oh * 4);
    if (out) {
      uint8_t header[8];
      memcpy(header, &ow, 4);
      memcpy(header + 4, &oh, 4);
      env->SetByteArrayRegion(out, 0, 8, reinterpret_cast<jbyte*>(header));
      env->SetByteArrayRegion(out, 8, ow * oh * 4, reinterpret_cast<jbyte*>(tmp.data()));
    }
  } else {
    // No quad: enhance full frame in place, dimensions unchanged.
    micam_native::documentEnhanceRgba(src, w, h, threshold);
    out = pixels;
    env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(src), 0);
    return out;
  }
  env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(src), JNI_ABORT);
  return out;
}

JNIEXPORT jbyteArray JNICALL
Java_org_micam_lisa_nativelib_NativeKernels_nativeCenterSquare(
    JNIEnv* env, jclass, jbyteArray pixels, jint w, jint h) {
  if (pixels == nullptr || w <= 0 || h <= 0) return pixels;
  const int side = w < h ? w : h;
  jbyteArray out = env->NewByteArray(side * side * 4);
  if (out == nullptr) return pixels;
  uint8_t* src = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(pixels, nullptr));
  uint8_t* dst = reinterpret_cast<uint8_t*>(env->GetByteArrayElements(out, nullptr));
  if (src && dst) micam_native::centerSquareCropRgba(src, w, h, dst);
  if (src) env->ReleaseByteArrayElements(pixels, reinterpret_cast<jbyte*>(src), JNI_ABORT);
  if (dst) env->ReleaseByteArrayElements(out, reinterpret_cast<jbyte*>(dst), 0);
  return out;
}

}  // extern "C"
