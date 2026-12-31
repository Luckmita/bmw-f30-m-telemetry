package com.bmw.f30telemetry.ui

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.Typeface
import com.bmw.f30telemetry.model.DrivingMode
import com.bmw.f30telemetry.model.OilThermalState
import com.bmw.f30telemetry.model.TelemetryState

/**
 * Renderiza a arte dinamica 512x512 para o Card Coolwalk (via ContentProvider URI).
 * Layout UNIFICADO ao Split-Screen M (BMW 320i F30 - Motor N20):
 *   - Cabecalho: Logo ///M TELEMETRY ampliado (+40%, 3 faixas inclinadas) + "F30 · N20"
 *   - Abaixo do logo: Card de Modo de Conducao Dark Carbon + lamina M inclinada + 3 segmentos
 *   - Blocos largura total: POTENCIA e TORQUE com barras inclinadas M Tricolore e Peak Hold
 *   - Rodape em 2 celulas Carbon: MEDIA (km/L) e OLEO (C · status)
 */
class MSportCardRenderer(private val sizePx: Int = 512) {

    companion object {
        const val COLOR_M_LIGHT_BLUE = 0xFF008AC9.toInt()
        const val COLOR_M_DARK_BLUE  = 0xFF003D78.toInt()
        const val COLOR_M_BLUE_SOFT  = 0xFF5B8EC9.toInt()
        const val COLOR_M_RED        = 0xFFE22718.toInt()
        const val COLOR_CARBON_BG    = 0xFF0B0D10.toInt()
        const val COLOR_PANEL        = 0xFF12161B.toInt()
        const val COLOR_BORDER       = 0xFF1E252E.toInt()
        const val COLOR_BORDER_BLUE  = 0xFF355A8A.toInt()
        const val COLOR_TEXT_PRIMARY = 0xFFE6EDF3.toInt()
        const val COLOR_TEXT_LABEL   = 0xFFD3E4F2.toInt()
        const val COLOR_TEXT_MUTED   = 0xFF8B98A5.toInt()
        const val COLOR_OIL_COLD     = 0xFF38BDF8.toInt()
        const val COLOR_OIL_IDEAL    = 0xFF22C55E.toInt()
        const val COLOR_OIL_AMBER    = 0xFFFF5A00.toInt()
        const val COLOR_OIL_HOT      = 0xFFEF4444.toInt()
    }

    private val bgPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val barPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val borderPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 2f
        color = COLOR_BORDER
    }
    private val titlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = COLOR_TEXT_PRIMARY
        textSize = 31f
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }
    private val subtitlePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = COLOR_TEXT_MUTED
        textSize = 18f
        typeface = Typeface.MONOSPACE
        textAlign = Paint.Align.RIGHT
    }
    private val valuePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = COLOR_TEXT_PRIMARY
        textSize = 72f
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    }
    private val unitPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = COLOR_TEXT_LABEL
        textSize = 24f
        typeface = Typeface.DEFAULT
    }
    private val mutedPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = COLOR_TEXT_MUTED
        textSize = 19f
    }

    fun render(state: TelemetryState): Bitmap {
        val bmp = Bitmap.createBitmap(sizePx, sizePx, Bitmap.Config.ARGB_8888)
        val c = Canvas(bmp)
        c.drawColor(COLOR_PANEL)

        // Faixa M Tricolore superior
        val stripeH = 10f
        barPaint.shader = null
        barPaint.color = COLOR_M_LIGHT_BLUE
        c.drawRect(0f, 0f, sizePx / 3f, stripeH, barPaint)
        barPaint.color = COLOR_M_DARK_BLUE
        c.drawRect(sizePx / 3f, 0f, (sizePx * 2f) / 3f, stripeH, barPaint)
        barPaint.color = COLOR_M_RED
        c.drawRect((sizePx * 2f) / 3f, 0f, sizePx.toFloat(), stripeH, barPaint)

        // Linha 1: Logo ///M TELEMETRY completo (+40%) + F30 · N20
        drawMLogoStripes(c, startX = 28f, topY = 26f, stripeW = 10f, stripeH = 38f, gap = 5f, skew = 9f)
        c.drawText("M TELEMETRY", 86f, 56f, titlePaint)
        c.drawText("F30 · N20", sizePx - 28f, 52f, subtitlePaint)

        // Linha 2: Card de Modo de Conducao ABAIXO do logo (y = 82..126)
        drawDriveModeBar(c, state.drivingMode, left = 28f, top = 82f, right = sizePx - 28f, bottom = 126f)

        // Linha 3: Bloco Potencia (topY = 140)
        val pPeakFrac = (state.peakPowerCv.toFloat() / state.profile.maxPowerCv.coerceAtLeast(1)).coerceIn(0f, 1f)
        drawGaugeRow(
            c = c,
            topY = 140f,
            label = "POTÊNCIA",
            value = state.powerCv.toString(),
            unit = "cv",
            peakText = "pk ${state.peakPowerCv} cv",
            fraction = state.powerFraction,
            peakFraction = pPeakFrac
        )

        // Linha 4: Bloco Torque (topY = 282)
        val tPeakFrac = (state.peakTorqueNm.toFloat() / state.profile.maxTorqueNm.coerceAtLeast(1)).coerceIn(0f, 1f)
        drawGaugeRow(
            c = c,
            topY = 282f,
            label = "TORQUE",
            value = state.torqueNm.toString(),
            unit = "Nm",
            peakText = "pk ${state.peakTorqueNm} Nm",
            fraction = state.torqueFraction,
            peakFraction = tPeakFrac
        )

        // Linha 5: Rodape em 2 celulas Carbon (y = 432..488)
        drawFooterCells(c, state, left = 28f, top = 432f, right = sizePx - 28f, bottom = 488f)

        return bmp
    }

    private fun drawMLogoStripes(
        c: Canvas,
        startX: Float,
        topY: Float,
        stripeW: Float,
        stripeH: Float,
        gap: Float,
        skew: Float
    ) {
        val colors = intArrayOf(COLOR_M_LIGHT_BLUE, COLOR_M_DARK_BLUE, COLOR_M_RED)
        barPaint.shader = null
        for (i in colors.indices) {
            val x = startX + i * (stripeW + gap)
            val path = Path().apply {
                moveTo(x + skew, topY)
                lineTo(x + skew + stripeW, topY)
                lineTo(x + stripeW, topY + stripeH)
                lineTo(x, topY + stripeH)
                close()
            }
            barPaint.color = colors[i]
            c.drawPath(path, barPaint)
        }
    }

    private fun drawDriveModeBar(
        c: Canvas,
        mode: DrivingMode,
        left: Float,
        top: Float,
        right: Float,
        bottom: Float
    ) {
        val (name, sub, borderColor, bladeColors, washStart, segColors) = when (mode) {
            DrivingMode.ECO_PRO -> ModeStyle(
                "ECO PRO", "EFFICIENCY", COLOR_M_LIGHT_BLUE,
                intArrayOf(COLOR_M_LIGHT_BLUE), 0x38008AC9,
                intArrayOf(COLOR_M_LIGHT_BLUE, COLOR_BORDER, COLOR_BORDER)
            )
            DrivingMode.COMFORT -> ModeStyle(
                "COMFORT", "BALANCED", COLOR_BORDER_BLUE,
                intArrayOf(COLOR_M_BLUE_SOFT), 0x55003D78,
                intArrayOf(COLOR_M_BLUE_SOFT, COLOR_M_DARK_BLUE, COLOR_BORDER)
            )
            DrivingMode.SPORT -> ModeStyle(
                "SPORT", "DYNAMIC", COLOR_M_RED,
                intArrayOf(COLOR_M_RED), 0x42E22718,
                intArrayOf(COLOR_M_RED, COLOR_M_RED, COLOR_M_RED)
            )
            DrivingMode.SPORT_PLUS, DrivingMode.DSC_OFF -> ModeStyle(
                if (mode == DrivingMode.DSC_OFF) "DSC OFF" else "SPORT+",
                "DSC MDM", COLOR_M_RED,
                intArrayOf(COLOR_M_LIGHT_BLUE, COLOR_M_DARK_BLUE, COLOR_M_RED), 0x4CE22718,
                intArrayOf(COLOR_M_LIGHT_BLUE, COLOR_M_DARK_BLUE, COLOR_M_RED)
            )
            DrivingMode.UNKNOWN -> ModeStyle(
                "--", "STANDBY", COLOR_BORDER,
                intArrayOf(COLOR_BORDER), 0x111E252E,
                intArrayOf(COLOR_BORDER, COLOR_BORDER, COLOR_BORDER)
            )
        }

        val rect = RectF(left, top, right, bottom)
        c.save()
        val clipPath = Path().apply { addRoundRect(rect, 4f, 4f, Path.Direction.CW) }
        c.clipPath(clipPath)

        // Base Carbon + wash horizontal suave da cor M
        bgPaint.shader = null
        bgPaint.color = COLOR_CARBON_BG
        c.drawRect(rect, bgPaint)
        bgPaint.shader = LinearGradient(
            left, 0f, left + rect.width() * 0.78f, 0f,
            intArrayOf(washStart, 0x000B0D10),
            null,
            Shader.TileMode.CLAMP
        )
        c.drawRect(rect, bgPaint)
        bgPaint.shader = null

        // Lamina esquerda (1 cor ou tripla ///M no SPORT+)
        val bladeTotalW = 10f
        val sliceW = bladeTotalW / bladeColors.size
        for (i in bladeColors.indices) {
            barPaint.color = bladeColors[i]
            c.drawRect(left + i * sliceW, top, left + (i + 1) * sliceW, bottom, barPaint)
        }
        c.restore()

        // Borda hairline
        val bPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.STROKE
            strokeWidth = 2f
            color = borderColor
        }
        c.drawRoundRect(rect, 4f, 4f, bPaint)

        // Nome do modo + sub-rotulo
        val namePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = COLOR_TEXT_PRIMARY
            textSize = 23f
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
            letterSpacing = 0.08f
        }
        val subPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = COLOR_TEXT_MUTED
            textSize = 15f
            typeface = Typeface.MONOSPACE
        }
        val textX = left + 24f
        val baseY = rect.centerY() + 8f
        c.drawText(name, textX, baseY, namePaint)
        val nameW = namePaint.measureText(name)
        c.drawText(sub, textX + nameW + 14f, baseY - 1f, subPaint)

        // 3 segmentos inclinados a direita
        val segW = 9f
        val segH = 22f
        val segGap = 6f
        val segSkew = 5f
        val segTop = rect.centerY() - segH / 2f
        val totalSegW = segColors.size * segW + (segColors.size - 1) * segGap + segSkew
        var sx = right - 18f - totalSegW
        for (col in segColors) {
            val path = Path().apply {
                moveTo(sx + segSkew, segTop)
                lineTo(sx + segSkew + segW, segTop)
                lineTo(sx + segW, segTop + segH)
                lineTo(sx, segTop + segH)
                close()
            }
            barPaint.color = col
            c.drawPath(path, barPaint)
            sx += segW + segGap
        }
    }

    private fun drawGaugeRow(
        c: Canvas,
        topY: Float,
        label: String,
        value: String,
        unit: String,
        peakText: String,
        fraction: Float,
        peakFraction: Float
    ) {
        c.drawText(label, 28f, topY + 20f, mutedPaint)
        mutedPaint.textAlign = Paint.Align.RIGHT
        c.drawText(peakText, sizePx - 28f, topY + 20f, mutedPaint)
        mutedPaint.textAlign = Paint.Align.LEFT

        c.drawText(value, 28f, topY + 86f, valuePaint)
        val valW = valuePaint.measureText(value)
        c.drawText(unit, 28f + valW + 10f, topY + 84f, unitPaint)

        // 24 segmentos individuais inclinados estilo OEM (Print 1):
        // apagados #252D38 (redline #4A1C22), acesos em Branco Gelo -> M Tricolore com ponta branca #FFFFFF
        val segCount = 24
        val gap = 4f
        val skew = 6f
        val topYBar = topY + 102f
        val barH = 22f
        val leftX = 28f
        val rightX = sizePx - 28f
        val totalW = rightX - leftX - skew
        val segW = (totalW - gap * (segCount - 1)) / segCount
        val activeIdx = (fraction.coerceIn(0f, 1f) * segCount).toInt() - 1
        val peakIdx = (peakFraction.coerceIn(0f, 1f) * segCount).toInt() - 1
        val redIdx = (segCount * 0.86f).toInt()

        barPaint.shader = null
        for (i in 0 until segCount) {
            val sx = leftX + i * (segW + gap)
            val f = i.toFloat() / (segCount - 1).coerceAtLeast(1)
            val color = when {
                i == activeIdx && fraction > 0.01f -> 0xFFFFFFFF.toInt()
                i < activeIdx && fraction > 0.01f -> when {
                    f < 0.25f -> 0xFFD8E2EC.toInt()
                    f < 0.52f -> COLOR_M_LIGHT_BLUE
                    f < 0.76f -> 0xFF1D63B8.toInt()
                    else -> COLOR_M_RED
                }
                i == peakIdx && peakIdx > activeIdx -> 0xBFE6EDF3.toInt()
                i >= redIdx -> 0xFF4A1C22.toInt()
                else -> 0xFF252D38.toInt()
            }
            val segPath = Path().apply {
                moveTo(sx + skew, topYBar)
                lineTo(sx + skew + segW, topYBar)
                lineTo(sx + segW, topYBar + barH)
                lineTo(sx, topYBar + barH)
                close()
            }
            barPaint.color = color
            c.drawPath(segPath, barPaint)
        }
    }

    private fun drawFooterCells(
        c: Canvas,
        state: TelemetryState,
        left: Float,
        top: Float,
        right: Float,
        bottom: Float
    ) {
        val gap = 12f
        val cellW = (right - left - gap) / 2f
        val leftCell = RectF(left, top, left + cellW, bottom)
        val rightCell = RectF(left + cellW + gap, top, right, bottom)

        bgPaint.color = COLOR_CARBON_BG
        c.drawRoundRect(leftCell, 4f, 4f, bgPaint)
        c.drawRoundRect(leftCell, 4f, 4f, borderPaint)
        c.drawRoundRect(rightCell, 4f, 4f, bgPaint)
        c.drawRoundRect(rightCell, 4f, 4f, borderPaint)

        val cellLabel = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = COLOR_TEXT_MUTED
            textSize = 15f
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
        }
        val cellVal = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = COLOR_TEXT_PRIMARY
            textSize = 21f
            typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
            textAlign = Paint.Align.RIGHT
        }

        c.drawText("MÉDIA", leftCell.left + 14f, leftCell.centerY() + 6f, cellLabel)
        c.drawText("%.1f km/L".format(state.avgConsKmL), leftCell.right - 14f, leftCell.centerY() + 7f, cellVal)

        val temp = state.oilTempC
        val (statusText, color) = when (state.oilThermalState) {
            OilThermalState.COLD -> "${temp}°C · FRIO" to COLOR_OIL_COLD
            OilThermalState.WARMING -> "${temp}°C · AQ." to COLOR_TEXT_LABEL
            OilThermalState.IDEAL -> "${temp}°C · OK" to COLOR_OIL_IDEAL
            OilThermalState.ELEVATED -> "${temp}°C · ALT" to COLOR_OIL_AMBER
            OilThermalState.HOT -> "${temp}°C · HOT" to COLOR_OIL_HOT
            else -> "--°C" to COLOR_TEXT_MUTED
        }
        c.drawText("ÓLEO", rightCell.left + 14f, rightCell.centerY() + 6f, cellLabel)
        cellVal.color = color
        c.drawText(statusText, rightCell.right - 14f, rightCell.centerY() + 7f, cellVal)
    }

    private data class ModeStyle(
        val name: String,
        val sub: String,
        val borderColor: Int,
        val bladeColors: IntArray,
        val washStart: Int,
        val segColors: IntArray
    )
}
