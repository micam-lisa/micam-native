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


## Ghidra-verified behaviour summaries (2026-12-15, tools Actions pipeline)

Decompiled in CI (Ghidra 12.2 headless, JNI-export functions only;
pseudocode stays in CI artifacts, never committed):

- **libYuvWatermark** (3 exports): `setup` stores a 6-int YUV layout block;
  `texture` uploads Y (GL_LUMINANCE) + subsampled UV (GL_LUMINANCE_ALPHA)
  planes as textures; `merge` glReadPixels at half resolution and copies
  rows back into Y/U/V planes with stride. Our RGBA alpha-mask blend is the
  stills-equivalent; the GL video pipeline itself is not reproduced.
- **libDocumentProcess** (20 exports): `DocumentShape.cpp` pipeline —
  CropAndEnhanceBitmap (crop by documentType → enhance → rgb2bitmap),
  EnhanceImage, ScanDocument (Bitmap/YUV), Align, Dewarp, finger/handwrite
  removal, normalization/rotation of scan points. Our warp+enhance covers
  crop/orient/enhance; finger/handwrite removal not reproduced.
- **libmiuiblursdk** (11 exports): functor-based BlurDrawable (blur ratio/
  mode/corner radii/mix-color/alpha). Our separable box blur covers the
  still-image blur behaviour.
- **HandGesture** (4 exports): init/detectGesture (returns hand count +
  rect)/unInit/setLogLevel over the ArcSoft engine. Not reproducible
  clean-room; smile trigger substitutes at the app layer.
- **System libs** (algoup/mianode/campostproc): JNI surfaces decompiled in
  CI artifacts for inventory; HAL-private, documented not ported.

## Deep-decompile addendum (2026-12-15, depth-2 callees, CI artifacts)

- `nativeEnhanceBitmap` structure: lock AndroidBitmap → pre-convert
  helper → core `EnhanceImage(w,h,documentType,src,dst,bool)` →
  post-convert helper → unlock. Our grayscale+stretch+threshold kernel
  matches the observable output class; exact internal adaptive algorithm
  of EnhanceImage was not fully recovered from pseudocode (inlined helpers),
  recorded as a known delta rather than guessed.
- `nativeCropAndEnhanceBitmap`: crop-by-documentType → enhance →
  rgb2bitmap, matching our warp→enhance order.
- Blur SDK: functor create/delete + enable/ratio/mode/mix-color controls
  around a blur kernel — our separable box blur covers stills.
- Watermark: GL texture upload + half-res readback merge (see earlier
  section) — depth-2 callees are GL/JNI plumbing, no hidden pixel ops.
- algoup/mianode/campostproc: deep pseudocode inventoried in CI artifacts;
  HAL-private, documented not ported.
