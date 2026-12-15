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

    external fun nativeYuvWatermark(
        dstY: ByteArray, yStride: Int, dstU: ByteArray, uStride: Int,
        dstV: ByteArray, vStride: Int, maskY: ByteArray, maskU: ByteArray,
        maskV: ByteArray, stride: Int, w: Int, h: Int, alphaScale: Int,
    ): ByteArray

    external fun nativeBlurWithMix(
        pixels: ByteArray, w: Int, h: Int, radius: Int,
        mixR: Int, mixG: Int, mixB: Int, mixRatio255: Int, alpha255: Int,
    ): ByteArray

    external fun nativeApplyLut(pixels: ByteArray, w: Int, h: Int, lut768: ByteArray): ByteArray

    external fun nativeScanDocument(gray: ByteArray, w: Int, h: Int): IntArray

    external fun nativeWarpDocument(pixels: ByteArray, w: Int, h: Int, corners8: IntArray, outW: Int, outH: Int): ByteArray

    external fun nativeDetectHand(pixels: ByteArray, w: Int, h: Int): IntArray

    external fun nativeCropAndEnhance(pixels: ByteArray, w: Int, h: Int, threshold: Int): ByteArray

    external fun nativeCenterSquare(pixels: ByteArray, w: Int, h: Int): ByteArray

    /** YUV420 planar watermark blend (stock merge semantics, CPU version). */
    fun yuvWatermark(
        dstY: ByteArray, yStride: Int, dstU: ByteArray, uStride: Int,
        dstV: ByteArray, vStride: Int, maskY: ByteArray, maskU: ByteArray,
        maskV: ByteArray, stride: Int, w: Int, h: Int, alphaScale: Int = 255,
    ) {
        if (nativeLoaded) {
            nativeYuvWatermark(dstY, yStride, dstU, uStride, dstV, vStride, maskY, maskU, maskV, stride, w, h, alphaScale)
        } else {
            fun blend(dst: ByteArray, ds: Int, mask: ByteArray, pw: Int, ph: Int) {
                for (y in 0 until ph) for (x in 0 until pw) {
                    val m = mask[y * stride + x].toInt() and 0xFF
                    val a = m * alphaScale.coerceIn(0, 255) / 255
                    val d = dst[y * ds + x].toInt() and 0xFF
                    dst[y * ds + x] = ((m * a + d * (255 - a)) / 255).toByte()
                }
            }
            blend(dstY, yStride, maskY, w, h)
            blend(dstU, uStride, maskU, w / 2, h / 2)
            blend(dstV, vStride, maskV, w / 2, h / 2)
        }
    }

    fun blurWithMix(pixels: ByteArray, w: Int, h: Int, radius: Int, mixR: Int, mixG: Int, mixB: Int, mixRatio255: Int, alpha255: Int = 255): ByteArray =
        if (nativeLoaded) nativeBlurWithMix(pixels, w, h, radius, mixR, mixG, mixB, mixRatio255, alpha255)
        else blurWithMixKotlin(pixels, w, h, radius, mixR, mixG, mixB, mixRatio255, alpha255)

    fun applyLut(pixels: ByteArray, w: Int, h: Int, lut768: ByteArray): ByteArray =
        if (nativeLoaded) nativeApplyLut(pixels, w, h, lut768) else applyLutKotlin(pixels, w, h, lut768)

    data class HandResult(val count: Int, val left: Int, val top: Int, val right: Int, val bottom: Int)

    /** Clean-room hand detection (skin blob); mirrors stock count+rect output shape. */
    fun detectHand(pixels: ByteArray, w: Int, h: Int): HandResult =
        if (nativeLoaded) {
            val r = nativeDetectHand(pixels, w, h)
            HandResult(r.getOrElse(0) { 0 }, r.getOrElse(1) { 0 }, r.getOrElse(2) { 0 }, r.getOrElse(3) { 0 }, r.getOrElse(4) { 0 })
        } else {
            detectHandKotlin(pixels, w, h)
        }

    /** Document quad corners [tl,tr,br,bl] x,y — or null. Grayscale input bytes. */
    fun scanDocument(gray: ByteArray, w: Int, h: Int): IntArray? {
        if (nativeLoaded) {
            val r = nativeScanDocument(gray, w, h)
            return if (r.size == 8 && r.any { it != 0 }) r else null
        }
        return scanDocumentKotlin(gray, w, h)
    }

    fun warpDocument(pixels: ByteArray, w: Int, h: Int, corners8: IntArray, outW: Int, outH: Int): ByteArray =
        if (nativeLoaded) nativeWarpDocument(pixels, w, h, corners8, outW, outH)
        else warpKotlin(pixels, w, h, corners8, outW, outH)

    /**
     * Crop+enhance combined (nativeCropAndEnhanceBitmap equivalent):
     * returns pixels + (outW, outH). Falls back to whole-frame enhance
     * when no quad is found (dimensions unchanged).
     */
    fun cropAndEnhance(pixels: ByteArray, w: Int, h: Int, threshold: Int = 128): Pair<ByteArray, Pair<Int, Int>> {
        if (nativeLoaded) {
            val raw = nativeCropAndEnhance(pixels, w, h, threshold)
            if (raw.size >= 8) {
                val ow = (raw[0].toInt() and 0xFF) or ((raw[1].toInt() and 0xFF) shl 8) or
                    ((raw[2].toInt() and 0xFF) shl 16) or ((raw[3].toInt() and 0xFF) shl 24)
                val oh = (raw[4].toInt() and 0xFF) or ((raw[5].toInt() and 0xFF) shl 8) or
                    ((raw[6].toInt() and 0xFF) shl 16) or ((raw[7].toInt() and 0xFF) shl 24)
                if (ow > 0 && oh > 0 && raw.size >= 8 + ow * oh * 4) {
                    return raw.copyOfRange(8, 8 + ow * oh * 4) to (ow to oh)
                }
            }
            return pixels to (w to h)
        }
        return cropAndEnhanceKotlin(pixels, w, h, threshold)
    }

    /** Centre-square crop (ShaderNativeUtil.getCenterSquareImage equivalent). */
    fun centerSquare(pixels: ByteArray, w: Int, h: Int): ByteArray =
        if (nativeLoaded) nativeCenterSquare(pixels, w, h) else centerSquareKotlin(pixels, w, h)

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
        // Near-flat frames (clean scans): stretching a ~0 range destroys the
        // image (everything -> black). Keep luma as-is below a sane range.
        val stretch = range >= 16
        for (i in 0 until n) {
            var v = if (stretch) ((lum[i] - mn) * 255 / range).coerceIn(0, 255) else lum[i]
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

// --- Kotlin fallbacks for remake kernels (mirror kernels.cpp) ---

internal fun NativeKernels.blurWithMixKotlin(
    pixels: ByteArray, w: Int, h: Int, radius: Int,
    mixR: Int, mixG: Int, mixB: Int, mixRatio255: Int, alpha255: Int,
): ByteArray {
    boxBlurKotlin(pixels, w, h, radius)
    val mix = mixRatio255.coerceIn(0, 255)
    for (i in 0 until w * h) {
        val o = i * 4
        pixels[o] = (((pixels[o].toInt() and 0xFF) * (255 - mix) + mixR * mix) / 255).toByte()
        pixels[o + 1] = (((pixels[o + 1].toInt() and 0xFF) * (255 - mix) + mixG * mix) / 255).toByte()
        pixels[o + 2] = (((pixels[o + 2].toInt() and 0xFF) * (255 - mix) + mixB * mix) / 255).toByte()
        pixels[o + 3] = (((pixels[o + 3].toInt() and 0xFF) * alpha255.coerceIn(0, 255)) / 255).toByte()
    }
    return pixels
}

internal fun NativeKernels.applyLutKotlin(pixels: ByteArray, w: Int, h: Int, lut768: ByteArray): ByteArray {
    require(lut768.size >= 768)
    for (i in 0 until w * h) {
        val o = i * 4
        pixels[o] = lut768[pixels[o].toInt() and 0xFF]
        pixels[o + 1] = lut768[256 + (pixels[o + 1].toInt() and 0xFF)]
        pixels[o + 2] = lut768[512 + (pixels[o + 2].toInt() and 0xFF)]
    }
    return pixels
}

internal fun NativeKernels.scanDocumentKotlin(gray: ByteArray, w: Int, h: Int): IntArray? {
    if (w <= 0 || h <= 0 || gray.size < w * h) return null
    var mn = 255; var mx = 0
    for (i in 0 until w * h) {
        val v = gray[i].toInt() and 0xFF
        if (v < mn) mn = v
        if (v > mx) mx = v
    }
    if (mx - mn < 40) return null
    val thr = (mn + mx) / 2
    var tlx = w; var tly = h; var trx = 0; var tryY = 0
    var brx = 0; var bry = 0; var blx = w; var bly = 0
    var found = false
    for (y in 0 until h) for (x in 0 until w) {
        if ((gray[y * w + x].toInt() and 0xFF) < thr) continue
        found = true
        if (x + y < tlx + tly) { tlx = x; tly = y }
        if (x - y > trx - tryY) { trx = x; tryY = y }
        if (x + y > brx + bry) { brx = x; bry = y }
        if (x - y < blx - bly) { blx = x; bly = y }
    }
    if (!found) return null
    val area2 = kotlin.math.abs(
        (tlx * tryY - trx * tly) + (trx * bry - brx * tryY) +
            (brx * bly - blx * bry) + (blx * tly - tlx * bly),
    )
    if (area2 < w * h / 10) return null
    return intArrayOf(tlx, tly, trx, tryY, brx, bry, blx, bly)
}

internal fun NativeKernels.warpKotlin(
    pixels: ByteArray, w: Int, h: Int, c: IntArray, outW: Int, outH: Int,
): ByteArray {
    val out = ByteArray(outW * outH * 4)
    if (outW <= 1 || outH <= 1) return out
    val x1 = c[0].toFloat(); val y1 = c[1].toFloat(); val x2 = c[2].toFloat(); val y2 = c[3].toFloat()
    val x3 = c[4].toFloat(); val y3 = c[5].toFloat(); val x4 = c[6].toFloat(); val y4 = c[7].toFloat()
    for (oy in 0 until outH) {
        val v = oy.toFloat() / (outH - 1)
        for (ox in 0 until outW) {
            val u = ox.toFloat() / (outW - 1)
            val topX = x1 + (x2 - x1) * u; val topY = y1 + (y2 - y1) * u
            val botX = x4 + (x3 - x4) * u; val botY = y4 + (y3 - y4) * u
            val leftX = x1 + (x4 - x1) * v; val leftY = y1 + (y4 - y1) * v
            val rightX = x2 + (x3 - x2) * v; val rightY = y2 + (y3 - y2) * v
            val bilX = (1 - u) * (1 - v) * x1 + u * (1 - v) * x2 + u * v * x3 + (1 - u) * v * x4
            val bilY = (1 - u) * (1 - v) * y1 + u * (1 - v) * y2 + u * v * y3 + (1 - u) * v * y4
            val fx = ((1 - v) * topX + v * botX + (1 - u) * leftX + u * rightX - bilX)
                .coerceIn(0f, (w - 1).toFloat())
            val fy = ((1 - v) * topY + v * botY + (1 - u) * leftY + u * rightY - bilY)
                .coerceIn(0f, (h - 1).toFloat())
            val ix = fx.toInt(); val iy = fy.toInt()
            val ix1 = minOf(ix + 1, w - 1); val iy1 = minOf(iy + 1, h - 1)
            val dx = fx - ix; val dy = fy - iy
            val d = (oy * outW + ox) * 4
            for (c in 0..3) {
                val p00 = pixels[(iy * w + ix) * 4 + c].toInt() and 0xFF
                val p10 = pixels[(iy * w + ix1) * 4 + c].toInt() and 0xFF
                val p01 = pixels[(iy1 * w + ix) * 4 + c].toInt() and 0xFF
                val p11 = pixels[(iy1 * w + ix1) * 4 + c].toInt() and 0xFF
                val top = p00 * (1 - dx) + p10 * dx
                val bot = p01 * (1 - dx) + p11 * dx
                out[d + c] = (top * (1 - dy) + bot * dy + 0.5f).toInt().coerceIn(0, 255).toByte()
            }
        }
    }
    return out
}

internal fun NativeKernels.detectHandKotlin(pixels: ByteArray, w: Int, h: Int): NativeKernels.HandResult {
    fun isSkin(x: Int, y: Int): Boolean {
        val o = (y * w + x) * 4
        val r = pixels[o].toInt() and 0xFF
        val g = pixels[o + 1].toInt() and 0xFF
        val b = pixels[o + 2].toInt() and 0xFF
        val mx = maxOf(r, g, b); val mn = minOf(r, g, b)
        return r > 95 && g > 40 && b > 20 && mx - mn > 15 &&
            kotlin.math.abs(r - g) > 15 && r > g && r > b
    }
    val n = w * h
    val seen = BooleanArray(n)
    var bestArea = 0L; var bl = 0; var bt = 0; var br = 0; var bb = 0
    val stack = IntArray(n)
    for (sy in 0 until h) for (sx in 0 until w) {
        val seed = sy * w + sx
        if (seen[seed] || !isSkin(sx, sy)) continue
        var area = 0L; var top = 0
        var l = sx; var t = sy; var r = sx; var b = sy
        stack[top++] = seed; seen[seed] = true
        while (top > 0) {
            val cur = stack[--top]
            val cx = cur % w; val cy = cur / w
            area++
            if (cx < l) l = cx; if (cx > r) r = cx
            if (cy < t) t = cy; if (cy > b) b = cy
            for (d in intArrayOf(-1, 1, -w, w)) {
                val ni = cur + d
                if (ni < 0 || ni >= n) continue
                val nx = ni % w; val ny = ni / w
                if (kotlin.math.abs(nx - cx) + kotlin.math.abs(ny - cy) != 1) continue
                if (!seen[ni] && isSkin(nx, ny)) {
                    seen[ni] = true
                    stack[top++] = ni
                }
            }
        }
        if (area > bestArea) {
            bestArea = area; bl = l; bt = t; br = r; bb = b
        }
    }
    val bboxArea = (br - bl + 1).toLong() * (bb - bt + 1)
    if (bestArea < n / 100 || bboxArea <= 0) return NativeKernels.HandResult(0, 0, 0, 0, 0)
    val solidity = bestArea.toDouble() / bboxArea
    val aspect = (bb - bt + 1).toDouble() / (br - bl + 1).coerceAtLeast(1)
    if (solidity > 0.45 && aspect > 0.55) {
        // Finger peaks from the top contour profile inside the blob bbox.
        val heights = IntArray(br - bl + 1)
        var maxH = 0
        for (x in bl..br) {
            var top = bb
            for (y in bt..bb) {
                if (isSkin(x, y)) { top = y; break }
            }
            heights[x - bl] = bb - top
            if (heights[x - bl] > maxH) maxH = heights[x - bl]
        }
        var fingers = 0
        if (maxH > 0) {
            val hi = maxH * 2 / 3
            val lo = maxH / 3
            var armed = true
            for (hh in heights) {
                if (hh >= hi && armed) { fingers++; armed = false }
                else if (hh <= lo) armed = true
            }
        }
        return NativeKernels.HandResult(
            if (fingers > 0) minOf(fingers, 5) else 1, bl, bt, br, bb,
        )
    }
    return NativeKernels.HandResult(0, 0, 0, 0, 0)
}

internal fun NativeKernels.cropAndEnhanceKotlin(
    pixels: ByteArray, w: Int, h: Int, threshold: Int,
): Pair<ByteArray, Pair<Int, Int>> {
    val gray = ByteArray(w * h)
    for (i in 0 until w * h) {
        val o = i * 4
        gray[i] = (((pixels[o].toInt() and 0xFF) * 299 +
            (pixels[o + 1].toInt() and 0xFF) * 587 +
            (pixels[o + 2].toInt() and 0xFF) * 114 + 500) / 1000).toByte()
    }
    val quad = NativeKernels.scanDocumentKotlin(gray, w, h)
        ?: return NativeKernels.documentKotlin(pixels.copyOf(), w, h, threshold) to (w to h)
    fun dist(x1: Int, y1: Int, x2: Int, y2: Int) =
        kotlin.math.hypot((x1 - x2).toDouble(), (y1 - y2).toDouble()).toInt()
    val ow = maxOf(dist(quad[0], quad[1], quad[2], quad[3]), dist(quad[6], quad[7], quad[4], quad[5]), 2)
    val oh = maxOf(dist(quad[0], quad[1], quad[6], quad[7]), dist(quad[2], quad[3], quad[4], quad[5]), 2)
    val warped = NativeKernels.warpKotlin(pixels, w, h, quad, ow, oh)
    return NativeKernels.documentKotlin(warped, ow, oh, threshold) to (ow to oh)
}

internal fun NativeKernels.centerSquareKotlin(pixels: ByteArray, w: Int, h: Int): ByteArray {
    val side = minOf(w, h)
    val ox = (w - side) / 2
    val oy = (h - side) / 2
    val out = ByteArray(side * side * 4)
    for (y in 0 until side) {
        System.arraycopy(pixels, ((oy + y) * w + ox) * 4, out, y * side * 4, side * 4)
    }
    return out
}
