/*******************************************************************************
 * File   : TempGauge.kt
 * Layer  : Android app / screen
 * Author : Omar Ahmed
 * Brief  : Horizontal temperature bar with a marker at the user's limit, so
 *          the distance to the alarm is visible at a glance (REQ-APP-03,
 *          REQ-APP-04). The fill turns red while the board reports ALARM:1.
 ******************************************************************************/
package com.cse322.homecontrol

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.util.AttributeSet
import android.util.TypedValue
import android.view.View
import androidx.core.content.ContextCompat
import androidx.core.content.res.ResourcesCompat
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

class TempGauge @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null,
) : View(context, attrs) {

    /** Temperature in tenths of a degree, null while unknown. */
    var temperatureTenths: Int? = null
        set(value) {
            field = value
            refresh()
        }

    var limit: Int = 0
        set(value) {
            field = value
            refresh()
        }

    var alarm: Boolean = false
        set(value) {
            field = value
            refresh()
        }

    private val density = resources.displayMetrics.density
    private val trackHeight = 10f * density
    private val tickHeight = 26f * density
    private val tickWidth = 3f * density

    private val trackPaint = paint(R.color.gauge_track)
    private val fillPaint = paint(R.color.accent)
    private val alertPaint = paint(R.color.alert)
    private val tickPaint = paint(R.color.ink)
    private val labelPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = ContextCompat.getColor(context, R.color.ink_muted)
        textSize = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 13f, resources.displayMetrics)
        typeface = ResourcesCompat.getFont(context, R.font.barlow_semicondensed_medium)
        textAlign = Paint.Align.CENTER
    }
    private val rect = RectF()

    private fun paint(colorRes: Int) = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = ContextCompat.getColor(context, colorRes)
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        val wanted = (tickHeight + labelPaint.textSize * 1.6f).toInt() + paddingTop + paddingBottom
        setMeasuredDimension(
            getDefaultSize(suggestedMinimumWidth, widthMeasureSpec),
            resolveSize(wanted, heightMeasureSpec),
        )
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val left = paddingLeft.toFloat()
        val right = (width - paddingRight).toFloat()
        val centerY = paddingTop + tickHeight / 2f
        val radius = trackHeight / 2f

        rect.set(left, centerY - radius, right, centerY + radius)
        canvas.drawRoundRect(rect, radius, radius, trackPaint)

        // Scale in tenths: 0..50 °C, widened so the limit and reading always fit.
        val temp = temperatureTenths
        val low = min(0, min(limit * 10 - 50, (temp ?: 0) - 50))
        val high = max(500, max(limit * 10 + 100, (temp ?: 0) + 50))
        fun xOf(tenths: Int) = left + (right - left) * (tenths - low).toFloat() / (high - low)

        if (temp != null) {
            rect.set(left, centerY - radius, max(left + trackHeight, xOf(temp)), centerY + radius)
            canvas.drawRoundRect(rect, radius, radius, if (alarm) alertPaint else fillPaint)
        }

        val tickX = xOf(limit * 10)
        rect.set(tickX - tickWidth / 2f, centerY - tickHeight / 2f, tickX + tickWidth / 2f, centerY + tickHeight / 2f)
        canvas.drawRoundRect(rect, tickWidth / 2f, tickWidth / 2f, tickPaint)

        val labelX = tickX.coerceIn(left + labelPaint.textSize, right - labelPaint.textSize)
        canvas.drawText(
            context.getString(R.string.gauge_limit_label, limit),
            labelX,
            centerY + tickHeight / 2f + labelPaint.textSize * 1.3f,
            labelPaint,
        )
    }

    private fun refresh() {
        contentDescription = context.getString(
            R.string.gauge_description,
            temperatureTenths?.let(::formatTenths) ?: context.getString(R.string.unknown),
            limit,
        )
        invalidate()
    }

    /** 275 -> "27.5", -4 -> "-0.4". Plain digits whatever the phone's locale. */
    private fun formatTenths(tenths: Int): String {
        val sign = if (tenths < 0) "-" else ""
        return "$sign${abs(tenths) / 10}.${abs(tenths) % 10}"
    }
}
