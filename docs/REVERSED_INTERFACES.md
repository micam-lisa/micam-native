# Reversed native interfaces (MiCam) → clean-room replacements

Method: JNI export inventory from the original APK libs (jadx/nm analysis in
`re-camera-app/inventory/native-exports.txt`) + on-device vendor inventory
(`adb root` HAL dump, 2026-12-15). Export *names* are factual interface
information; no Xiaomi code, data, or binaries are included in this repo.

| Stock library | Key JNI exports (decoded) | Clean-room replacement here | Predictable? |
|---|---|---|---|
| `libYuvWatermark.so` | `YuvTextureJNI.setup/texture/merge` (GL texture watermark pipeline) | `watermarkBlendRgba` (alpha-mask composite over RGBA) | Behaviour-equivalent for stills; GL pipeline not reproduced |
| `libDocumentProcess.so` | `DocumentProcessJNI.nativeScanDocumentBitmap/YUV`, `nativeCropAndEnhance*`, `nativeAlignDocumentBitmap`, `nativeDewarpBitmap`, `nativeEnhanceBitmap`, `nativeCropImageBitmap`, `nativeNormalizationPoints`, `nativeRotateDocumentYUVScanPoints`, `nativeFingerRemoveBitmap`, `nativeHandwriteRemoveBitmap`, `nativeInit/Release/IsAvailable/GetVersion/SupportFeatures` (versioned `@@DOCDET_1.0`) | `documentEnhanceRgba` (grayscale+stretch+threshold) + perspective warp in camera-core | Enhance reproduced; scan/dewarp approximated in app layer (DocumentPerspective) |
| `libmiuiblursdk.so` | `BlurDrawable.nCreateNativeFunctor`, `nEnableBlur`, `nSetBlurRatio`, `nSetBlurMode`, `nSetAlpha`, `nAddMixColor`, `nClearMixColor`, `nSetBlurCornerRadii`, `nNeedUpdateBounds`, `nDeleteNativeFunctor` | `boxBlurRgba` separable blur kernel | Blur reproduced; drawable/functor plumbing not needed app-side |
| `libcolorfix_jni.so` | colour-style JNI (styles LUT pipeline) | `colorFixRgba` kinds mono/sepia/vivid/cool/warm (math documented in camera-core) | Clean-room equivalents, not stock LUTs |
| `libcamera_arcsoft_handgesture.so` (+`libhandengine.arcsoft.so`) | `HandGesture.init/detectGesture/unInit/setLogLevel` | none (proprietary gesture engine) — smile trigger substitutes at app layer | Not reproducible clean-room short of a new gesture model |
| `libcamera_algoup_jni.xiaomi.so`, `libcamera_mianode_jni.xiaomi.so`, `libmicampostproc_client.so`, `vendor.xiaomi.hardware.campostproc@1.0.so` (system_ext, community vendor tree) | MiVi2/campostproc HAL JNI + HAL service | none — HAL-private by design (see native-ports specs) | Not portable; app-layer equivalents live in camera-core |
| `libbarhopper_v3.so` | ML Kit BarhopperV3 (`createNative`, `recognize*Native`) | ML Kit standalone artifact directly (same upstream project, not Xiaomi) | Equivalent via maintained ML Kit |
| ijkplayer (`libijk*`) | player JNI | none (editor surface out of scope) | — |

## Notes

- Stock libs use versioned symbol suffixes (`@@DOCDET_1.0`, `@@VERS_1.0`) —
  our replacements export unversioned `org.micam.lisa.native.NativeKernels`
  symbols; they integrate with micam-lisa apps only, never as drop-in
  Xiaomi replacements.
- System/HAL libs stay out of scope forever (HAL-reality rule): this repo
  covers the *app-bundled* algorithmic libraries that are clean-room
  reproducible.
