#include <jni.h>
#include <functional>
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
