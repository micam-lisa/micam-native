package org.micam.lisa.nativelib

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class NativeKernelsTest {

    private fun rgba(vararg px: Int): ByteArray {
        // px packed as 0xRRGGBB per pixel
        val out = ByteArray(px.size * 4)
        for (i in px.indices) {
            out[i * 4] = (px[i] shr 16).toByte()
            out[i * 4 + 1] = (px[i] shr 8).toByte()
            out[i * 4 + 2] = px[i].toByte()
            out[i * 4 + 3] = 0xFF.toByte()
        }
        return out
    }

    private fun chan(b: ByteArray, i: Int, c: Int) = b[i * 4 + c].toInt() and 0xFF

    @Test
    fun document_stretchesAndBinarizes() {
        val px = rgba(0x0A0A0A, 0xC8C8C8)
        NativeKernels.documentKotlin(px, 2, 1, threshold = 128)
        assertEquals(0, chan(px, 0, 0))
        assertEquals(255, chan(px, 1, 0))
    }

    @Test
    fun colorFix_monoEqualizes() {
        val px = rgba(0xC8320A)
        NativeKernels.colorFixKotlin(px, 1, 1, kind = 1)
        assertEquals(chan(px, 0, 0), chan(px, 0, 1))
        assertEquals(chan(px, 0, 1), chan(px, 0, 2))
    }

    @Test
    fun boxBlur_reducesSpike() {
        val w = 5; val h = 5
        val px = rgba(*IntArray(w * h) { 0x646464 })
        px[(2 * w + 2) * 4] = 0xFF.toByte()
        px[(2 * w + 2) * 4 + 1] = 0xFF.toByte()
        px[(2 * w + 2) * 4 + 2] = 0xFF.toByte()
        NativeKernels.boxBlurKotlin(px, w, h, radius = 1)
        assertTrue("spike should be reduced", chan(px, 2 * w + 2, 0) < 255)
    }

    @Test
    fun watermarkBlend_fullAlphaReplaces() {
        val dst = rgba(0x000000)
        val mask = rgba(0xFF0000)
        NativeKernels.watermarkBlendKotlin(dst, mask, 1, 1, alphaScale = 255)
        assertEquals(255, chan(dst, 0, 0))
        assertEquals(0, chan(dst, 0, 1))
    }
}

class NativeKernelsRemakeTest {

    private fun rgba(vararg px: Int): ByteArray {
        val out = ByteArray(px.size * 4)
        for (i in px.indices) {
            out[i * 4] = (px[i] shr 16).toByte()
            out[i * 4 + 1] = (px[i] shr 8).toByte()
            out[i * 4 + 2] = px[i].toByte()
            out[i * 4 + 3] = 0xFF.toByte()
        }
        return out
    }

    @Test
    fun lut_identityAndInvert() {
        val px = rgba(0x102030)
        val identity = ByteArray(768) { (it % 256).toByte() }
        NativeKernels.applyLutKotlin(px.copyOf(), 1, 1, identity)
        val inv = ByteArray(768) { (255 - (it % 256)).toByte() }
        val out = NativeKernels.applyLutKotlin(px.copyOf(), 1, 1, inv)
        assertEquals(239, out[0].toInt() and 0xFF)
    }

    @Test
    fun scanAndWarp_findsBrightQuad() {
        val w = 40; val h = 40
        val gray = ByteArray(w * h) { 10 }
        for (y in 10..29) for (x in 8..31) gray[y * w + x] = 220.toByte()
        val quad = NativeKernels.scanDocumentKotlin(gray, w, h)
        assertTrue(quad != null)
        quad!!
        assertTrue(quad[0] in 6..10 && quad[1] in 8..12)
        // Warp a gray RGBA version and check centre is bright.
        val img = rgba(*IntArray(w * h) { 0x0A0A0A })
        for (y in 10..29) for (x in 8..31) {
            val o = (y * w + x) * 4
            img[o] = 220.toByte(); img[o + 1] = 220.toByte(); img[o + 2] = 220.toByte()
        }
        val warped = NativeKernels.warpKotlin(img, w, h, quad, 24, 20)
        val centre = (10 * 24 + 12) * 4
        assertTrue((warped[centre].toInt() and 0xFF) > 180)
    }

    @Test
    fun detectHand_skinBlobIsPalmLike() {
        val w = 32; val h = 32
        // 32x32 black frame, skin-tone palm block centre (200,150,120).
        val img = ByteArray(w * h * 4) { 0 }
        for (y in 10..22) for (x in 10..22) {
            val o = (y * w + x) * 4
            img[o] = 200.toByte(); img[o + 1] = 150.toByte(); img[o + 2] = 120.toByte(); img[o + 3] = 0xFF.toByte()
        }
        val r = NativeKernels.detectHandKotlin(img, w, h)
        assertEquals(1, r.count)
        assertTrue(r.left in 8..12 && r.right in 20..24)
    }

    @Test
    fun detectHand_emptyFrameIsZero() {
        val img = ByteArray(16 * 16 * 4)
        val r = NativeKernels.detectHandKotlin(img, 16, 16)
        assertEquals(0, r.count)
    }
}

class NativeKernelsRemake2Test {

    @Test
    fun centerSquare_picksMiddle() {
        val w = 4; val h = 2
        val px = ByteArray(w * h * 4)
        for (i in 0 until w * h) {
            px[i * 4] = i.toByte(); px[i * 4 + 3] = 0xFF.toByte()
        }
        val out = org.micam.lisa.nativelib.NativeKernels.centerSquareKotlin(px, w, h)
        // side=2, ox=1: rows (1,2) and (5,6) reds
        assertEquals(8 * 4, out.size)
        assertEquals(1, out[0].toInt() and 0xFF)
        assertEquals(5, out[8].toInt() and 0xFF)
    }

    @Test
    fun cropAndEnhance_findsQuadAndWarps() {
        val w = 40; val h = 40
        val gray = ByteArray(w * h) { 10 }
        val img = ByteArray(w * h * 4)
        for (y in 0 until h) for (x in 0 until w) {
            val o = (y * w + x) * 4
            val v = if (x in 8..31 && y in 10..29) 220 else 10
            img[o] = v.toByte(); img[o + 1] = v.toByte(); img[o + 2] = v.toByte(); img[o + 3] = 0xFF.toByte()
            gray[y * w + x] = v.toByte()
        }
        val (out, size) = org.micam.lisa.nativelib.NativeKernels.cropAndEnhanceKotlin(img, w, h, threshold = 128)
        assertTrue(size.first in 20..26)
        val centre = (size.second / 2 * size.first + size.first / 2) * 4
        assertEquals(255, out[centre].toInt() and 0xFF)
    }

    @Test
    fun detectHand_countsFingerPeaks() {
        val w = 36; val h = 32
        val img = ByteArray(w * h * 4)
        fun skin(x: Int, y: Int) {
            val o = (y * w + x) * 4
            img[o] = 200.toByte(); img[o + 1] = 150.toByte(); img[o + 2] = 120.toByte(); img[o + 3] = 0xFF.toByte()
        }
        // Palm base y=22..26 full width x=4..31; four fingers y=4..26 at bars.
        for (y in 22..26) for (x in 4..31) skin(x, y)
        for (bx in intArrayOf(4, 12, 20, 28)) for (y in 4..26) for (x in bx until bx + 4) skin(x, y)
        val r = org.micam.lisa.nativelib.NativeKernels.detectHandKotlin(img, w, h)
        assertTrue("expected >=3 fingers, got ${r.count}", r.count >= 3)
    }
}
