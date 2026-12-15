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
