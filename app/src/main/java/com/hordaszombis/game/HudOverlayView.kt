package com.hordaszombis.game

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.view.View

class HudOverlayView(context: Context) : View(context) {

    private val labelBuf = FloatArray(6 * 64)
    private var labelCount = 0

    private val textPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
        textAlign = Paint.Align.CENTER
    }
    private val strokePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
        textAlign = Paint.Align.CENTER
        style = Paint.Style.STROKE
        strokeWidth = 7f
        color = Color.argb(230, 8, 12, 20)
    }
    private val pillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.FILL
    }
    private val pillStroke = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        style = Paint.Style.STROKE
        strokeWidth = 3f
    }
    private val rect = RectF()
    private val density = resources.displayMetrics.density

    var showLabels: Boolean = false

    fun refreshLabels() {
        if (!showLabels) {
            if (labelCount != 0) {
                labelCount = 0
                invalidate()
            }
            return
        }
        labelCount = NativeBridge.nativePollLabels(labelBuf)
        invalidate()
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        if (!showLabels || labelCount <= 0) return

        val w = width.toFloat()
        val h = height.toFloat()

        for (i in 0 until labelCount) {
            val base = i * 6
            val sx = labelBuf[base + 0] * w
            val sy = labelBuf[base + 1] * h
            val sc = labelBuf[base + 2]
            val kind = labelBuf[base + 3].toInt()
            val p1 = labelBuf[base + 4].toInt()
            val p2 = labelBuf[base + 5].toInt()

            when (kind) {
                0, 1 -> {
                    // Holographic Multiplier Gate crisp label (+12, x2, -5, /2)
                    val opStr = when (p1) {
                        0 -> "+$p2"
                        1 -> "×$p2"
                        2 -> "−$p2"
                        3 -> "÷$p2"
                        else -> "+$p2"
                    }
                    val ts = (28f * density * sc).coerceIn(14f * density, 40f * density)
                    textPaint.textSize = ts
                    strokePaint.textSize = ts
                    strokePaint.strokeWidth = ts * 0.20f
                    textPaint.color = if (kind == 0) Color.rgb(225, 248, 255) else Color.rgb(255, 232, 226)

                    // Subtle glowing badge behind gate numeral
                    val padX = ts * 0.95f
                    val padY = ts * 0.56f
                    rect.set(sx - padX, sy - padY, sx + padX, sy + padY)
                    pillPaint.color = if (kind == 0) Color.argb(175, 10, 88, 168) else Color.argb(175, 168, 20, 26)
                    pillStroke.color = if (kind == 0) Color.rgb(86, 204, 255) else Color.rgb(255, 110, 96)
                    canvas.drawRoundRect(rect, 10f * density, 10f * density, pillPaint)
                    canvas.drawRoundRect(rect, 10f * density, 10f * density, pillStroke)

                    val ty = sy + ts * 0.35f
                    canvas.drawText(opStr, sx, ty, strokePaint)
                    canvas.drawText(opStr, sx, ty, textPaint)
                }

                2 -> {
                    // Supply Crate floating tag (Weapon / +Troops / Turret / Shield + HP)
                    val rType = p1 / 100
                    val rParam = p1 % 100
                    val title = when (rType) {
                        0 -> Strings.weaponShort(rParam)
                        1 -> "+$rParam ${Strings.t("TROPAS", "TROOPS")}"
                        2 -> Strings.t("ESCUDO", "SHIELD")
                        3 -> Strings.t("TORRETA", "TURRET")
                        else -> "BOTÍN"
                    }
                    val ts = (13.5f * density * sc).coerceIn(10f * density, 17f * density)
                    textPaint.textSize = ts
                    strokePaint.textSize = ts
                    strokePaint.strokeWidth = 3.5f * density

                    val bw = textPaint.measureText(title) + 18f * density
                    val bh = ts * 2.15f
                    rect.set(sx - bw * 0.5f, sy - bh * 0.5f, sx + bw * 0.5f, sy + bh * 0.5f)
                    pillPaint.color = Color.argb(195, 20, 24, 34)
                    pillStroke.color = Color.rgb(250, 204, 21)
                    canvas.drawRoundRect(rect, 7f * density, 7f * density, pillPaint)
                    canvas.drawRoundRect(rect, 7f * density, 7f * density, pillStroke)

                    textPaint.color = Color.rgb(254, 240, 138)
                    canvas.drawText(title, sx, sy - ts * 0.1f, textPaint)
                    textPaint.textSize = ts * 0.85f
                    textPaint.color = Color.WHITE
                    canvas.drawText("HP $p2", sx, sy + ts * 0.85f, textPaint)
                }

                3, 4, 5, 6, 7, 8 -> {
                    // Floating combat callouts (dmg, crit, gate+, gate-, merge, weapon pickup!)
                    val alpha = (sc * 255f).toInt().coerceIn(0, 255)
                    val txt = when (kind) {
                        3 -> "$p1"
                        4 -> "${p1}!"
                        5 -> "+$p1 ${Strings.t("TROPAS", "TROOPS")}"
                        6 -> "$p1"
                        7 -> Strings.t("¡FUSIÓN ×$p1!", "MERGE ×$p1!")
                        8 -> "★ ${Strings.weaponShort(p1)} ★"
                        else -> ""
                    }
                    val baseSize = when (kind) {
                        7, 8 -> 20f
                        4, 5, 6 -> 17f
                        else -> 13f
                    }
                    val ts = baseSize * density
                    textPaint.textSize = ts
                    strokePaint.textSize = ts
                    strokePaint.strokeWidth = 4f * density
                    strokePaint.alpha = alpha

                    textPaint.color = when (kind) {
                        4 -> Color.argb(alpha, 255, 210, 50)
                        5 -> Color.argb(alpha, 72, 218, 255)
                        6 -> Color.argb(alpha, 255, 86, 86)
                        7 -> Color.argb(alpha, 255, 224, 72)
                        8 -> Color.argb(alpha, 110, 255, 165)
                        else -> Color.argb(alpha, 255, 255, 255)
                    }
                    canvas.drawText(txt, sx, sy, strokePaint)
                    canvas.drawText(txt, sx, sy, textPaint)
                }
            }
        }
    }
}
