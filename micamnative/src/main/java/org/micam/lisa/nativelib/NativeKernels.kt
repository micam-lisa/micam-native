package org.micam.lisa.nativelib

import android.util.Log
import kotlin.math.roundToInt

/**
 * Clean-room native kernels (C++ in `libmicamnative.so`) with pure-Kotlin
 * fallbacks used when the library cannot load. Buffers are RGBA8888
 * ByteArrays (w*h*4), mutated in place and returned for chaining.
 *
 * Replaces, at the app layer: libYuvWatermark (watermark blend),
 * libmiuiblursdk (box blur), libDocumentProcess (document enhance),
 * libcolorfix (colour filters). See docs/REVERSED_INTERFACES.md.
 * No Xiaomi binaries or code are included.
 */
object NativeKernels {

    private val nativeLoaded: Boolean = try {
        System.loadLibrary("micamnative")
        true
    } catch (t: Throwable) {
        Log.w(TAG, "libmicamnative unavailable, Kotlin fallbacks active: ${t.message}")
        false
    }

    val isNativeAvailable: Boolean get() = nativeLoaded

    external fun nativeBoxBlur(pixels: ByteArray, w: Int, h: Int, radius: Int): ByteArray
    external fun nativeDocument(pixels: ByteArray, w: Int, h: Int, threshold: Int): ByteArray
    external fun nativeColorFix(pixels: ByteArray, w: Int, h: Int, kind: Int): ByteArray
    external fun nativeWatermarkBlend(dst: ByteArray, mask: ByteArray, w: Int, h: Int, alphaScale: Int): ByteArray

    fun boxBlur(pixels: ByteArray, w: Int, h: Int, radius: Int): ByteArray =
        if (nativeLoaded) nativeBoxBlur(pixels, w, h, radius) else boxBlurKotlin(pixels, w, h, radius)

    fun document(pixels: ByteArray, w: Int, h: Int, threshold: Int = -1): ByteArray =
        if (nativeLoaded) nativeDocument(pixels, w, h, threshold) else documentKotlin(pixels, w, h, threshold)

    /** kind: 0 none, 1 mono, 2 sepia, 3 vivid, 4 cool, 5 warm. */
    fun colorFix(pixels: ByteArray, w: Int, h: Int, kind: Int): ByteArray =
        if (nativeLoaded) nativeColorFix(pixels, w, h, kind) else colorFixKotlin(pixels, w, h, kind)

    fun watermarkBlend(dst: ByteArray, mask: ByteArray, w: Int, h: Int, alphaScale: Int = 255): ByteArray =
        if (nativeLoaded) nativeWatermarkBlend(dst, mask, w, h, alphaScale)
        else watermarkBlendKotlin(dst, mask, w, h, alphaScale)

    // -- Kotlin fallbacks (mirror kernels.cpp math) --------------------------

    internal fun boxBlurKotlin(pixels: ByteArray, w: Int, h: Int, radius: Int): ByteArray {
        if (radius <= 0) return pixels
        val tmp = pixels.copyOf()
        fun px(b: ByteArray, x: Int, y: Int, c: Int) =
            b[(y * w + x) * 4 + c].toInt() and 0xFF
        // horizontal src->tmp
        for (y in 0 until h) for (x in 0 until w) {
            var r = 0; var g = 0; var b = 0; var n = 0
            for (dx in -radius..radius) {
                val sx = (x + dx).coerceIn(0, w - 1)
                r += px(pixels, sx, y, 0); g += px(pixels, sx, y, 1); b += px(pixels, sx, y, 2); n++
            }
            val o = (y * w + x) * 4
            tmp[o] = (r / n).toByte(); tmp[o + 1] = (g / n).toByte(); tmp[o + 2] = (b / n).toByte()
        }
        // vertical tmp->pixels
        for (y in 0 until h) for (x in 0 until w) {
            var r = 0; var g = 0; var b = 0; var n = 0
            for (dy in -radius..radius) {
                val sy = (y + dy).coerceIn(0, h - 1)
                r += px(tmp, x, sy, 0); g += px(tmp, x, sy, 1); b += px(tmp, x, sy, 2); n++
            }
            val o = (y * w + x) * 4
            pixels[o] = (r / n).toByte(); pixels[o + 1] = (g / n).toByte(); pixels[o + 2] = (b / n).toByte()
        }
        return pixels
    }

    internal fun documentKotlin(pixels: ByteArray, w: Int, h: Int, threshold: Int): ByteArray {
        var mn = 255; var mx = 0
        val n = w * h
        val lum = IntArray(n)
        for (i in 0 until n) {
            val o = i * 4
            val l = ((((pixels[o].toInt() and 0xFF) * 299) +
                ((pixels[o + 1].toInt() and 0xFF) * 587) +
                ((pixels[o + 2].toInt() and 0xFF) * 114) + 500) / 1000)
            lum[i] = l
            if (l < mn) mn = l
            if (l > mx) mx = l
        }
        val range = maxOf(1, mx - mn)
        val thr = threshold.coerceIn(0, 255)
        for (i in 0 until n) {
            var v = ((lum[i] - mn) * 255 / range).coerceIn(0, 255)
            if (threshold >= 0) v = if (v >= thr) 255 else 0
            val o = i * 4
            pixels[o] = v.toByte(); pixels[o + 1] = v.toByte(); pixels[o + 2] = v.toByte()
        }
        return pixels
    }

    internal fun colorFixKotlin(pixels: ByteArray, w: Int, h: Int, kind: Int): ByteArray {
        if (kind == 0) return pixels
        for (i in 0 until w * h) {
            val o = i * 4
            var r = pixels[o].toInt() and 0xFF
            var g = pixels[o + 1].toInt() and 0xFF
            var b = pixels[o + 2].toInt() and 0xFF
            when (kind) {
                1 -> {
                    val l = (299 * r + 587 * g + 114 * b + 500) / 1000
                    r = l; g = l; b = l
                }
                2 -> {
                    val tr = ((393 * r + 769 * g + 189 * b) / 1000).coerceIn(0, 255)
                    val tg = ((349 * r + 686 * g + 168 * b) / 1000).coerceIn(0, 255)
                    val tb = ((272 * r + 534 * g + 131 * b) / 1000).coerceIn(0, 255)
                    r = tr; g = tg; b = tb
                }
                3 -> {
                    val l = (299 * r + 587 * g + 114 * b + 500) / 1000
                    r = (l + (r - l) * 1.35f).roundToInt().coerceIn(0, 255)
                    g = (l + (g - l) * 1.35f).roundToInt().coerceIn(0, 255)
                    b = (l + (b - l) * 1.35f).roundToInt().coerceIn(0, 255)
                }
                4 -> {
                    r = (r * 0.88f).roundToInt().coerceIn(0, 255)
                    b = (b * 1.12f).roundToInt().coerceIn(0, 255)
                }
                5 -> {
                    r = (r * 1.12f).roundToInt().coerceIn(0, 255)
                    b = (b * 0.82f).roundToInt().coerceIn(0, 255)
                }
            }
            pixels[o] = r.toByte(); pixels[o + 1] = g.toByte(); pixels[o + 2] = b.toByte()
        }
        return pixels
    }

    internal fun watermarkBlendKotlin(
        dst: ByteArray, mask: ByteArray, w: Int, h: Int, alphaScale: Int,
    ): ByteArray {
        val scale = alphaScale.coerceIn(0, 255)
        for (i in 0 until w * h) {
            val o = i * 4
            val a = ((mask[o + 3].toInt() and 0xFF) * scale) / 255
            val inv = 255 - a
            for (c in 0..2) {
                val m = mask[o + c].toInt() and 0xFF
                val d = dst[o + c].toInt() and 0xFF
                dst[o + c] = ((m * a + d * inv) / 255).toByte()
            }
        }
        return dst
    }

    private const val TAG = "NativeKernels"
}
