# micam-native

Clean-room native replacements for the app-bundled native libraries of the
original MiCam (`com.android.camera` 5.1.001380.0, community Android 17 port
baseline for `lisa`). Interfaces were reversed from JNI export inventories
(jadx/nm) — see [`docs/REVERSED_INTERFACES.md`](docs/REVERSED_INTERFACES.md)
and `re-camera-app/inventory/native-exports.txt`.

**No Xiaomi binaries or code are included or redistributed.** Everything
here is original C++/Kotlin written from observed interface/behaviour only.

## Contents

- `cpp/kernels.{h,cpp}` — pure pixel kernels: separable box blur
  (`libmiuiblursdk` equivalent), document enhance
  (`libDocumentProcess` equivalent: grayscale/contrast/threshold),
  colour fixes (`libcolorfix_jni` equivalent), watermark alpha blend
  (`libYuvWatermark` equivalent).
- `cpp/jni_bridge.cpp` — JNI exports for `org.micam.lisa.native.NativeKernels`.
- `NativeKernels.kt` — JNI facade with pure-Kotlin fallbacks (identical
  math) for environments where the `.so` cannot load; JVM-tested.
- HAL-private libs (algoup/mianode/campostproc, ArcSoft gesture, ijkplayer)
  are documented in `NativeLibSpecs` (sibling repo `native-ports`) and are
  deliberately **not** reimplemented here.

Build (NDK/CMake, arm64-v8a; CI-first via GitHub Actions):

```bash
gradle :micamnative:testDebugUnitTest :micamnative:assembleRelease
```

HAL is proprietary Qualcomm/Xiaomi; this library is app-layer native code
for micam-lisa apps, not a HAL component.

All shipped `.so` files are **16 KB page-aligned** (ELF LOAD segments
`0x4000`, verified from CI artifacts for arm64-v8a and x86_64; ML Kit
bundled libs in the app APK likewise) via `-Wl,-z,max-page-size=16384`
and `useLegacyPackaging=false`.

## License

Apache-2.0 (this repo's original code only).
