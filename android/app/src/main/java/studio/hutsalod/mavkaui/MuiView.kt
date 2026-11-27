package studio.hutsalod.mavkaui

import android.content.Context
import android.graphics.*
import android.view.*
import android.widget.OverScroller

/** Власний рендер: C-рушій рахує layout і display list, тут лише малюємо Canvas-ом (GPU-прискорений) і ловимо жести. */
class MuiView(ctx: Context, private val script: String? = null) : View(ctx) {
    private external fun nativeInit(script: String?)
    private external fun nativeApplyFrame(): Boolean
    private external fun nativeLayout(w: Float, h: Float)
    private external fun nativeCommands(): FloatArray
    private external fun nativeTexts(): Array<String?>
    private external fun nativeScroll(x: Float, y: Float, dy: Float): Boolean
    private external fun nativeTap(x: Float, y: Float): Boolean
    private external fun nativeHitField(x: Float, y: Float): Array<String>?
    private external fun nativeText(event: String, text: String)
    private external fun nativeTick(dtMs: Float): Boolean
    private external fun nativeReply(tag: String, status: String, body: String)

    val services: Services? = (ctx as? android.app.Activity)?.let { Services(it) }

    // Анімації рушія (перемикач, прогрес, перехід екрана): цикл кадрів живе, лише поки є що анімувати.
    private var animating = false
    private var lastFrame = 0L
    private val animStep = object : Runnable {
        override fun run() {
            val now = System.nanoTime(); val dt = (now - lastFrame) / 1_000_000f; lastFrame = now
            val active = nativeTick(dt)
            nativeLayout(width / d, height / d); invalidate()
            if (active) postOnAnimation(this) else animating = false
        }
    }
    private fun kickAnimation() {
        if (!animating && nativeTick(0f)) { animating = true; lastFrame = System.nanoTime(); postOnAnimation(animStep) }
    }

    private var fieldEvent: String? = null
    private var fieldText = StringBuilder()

    private val d = ctx.resources.displayMetrics.density
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val scroller = OverScroller(ctx)
    private var flingY = 0
    private var flingPt = PointF()

    // Рушій працює в dp: усе, що в пікселях, ділимо/множимо на density.
    @Suppress("unused") // викликається з C
    fun measure(text: String, size: Float, bold: Boolean): FloatArray {
        paint.textSize = size * d
        paint.typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        val fm = paint.fontMetrics
        return floatArrayOf(paint.measureText(text) / d, (fm.descent - fm.ascent) / d)
    }

    private val detector = GestureDetector(ctx, object : GestureDetector.SimpleOnGestureListener() {
        override fun onDown(e: MotionEvent) = true.also { scroller.forceFinished(true) }
        override fun onSingleTapUp(e: MotionEvent): Boolean {
            val f = nativeHitField(e.x / d, e.y / d)
            val imm = context.getSystemService(Context.INPUT_METHOD_SERVICE) as android.view.inputmethod.InputMethodManager
            if (f != null) {
                fieldEvent = f[0]; fieldText = StringBuilder(f[1])
                requestFocus(); imm.restartInput(this); imm.showSoftInput(this, 0)
                return true
            }
            fieldEvent = null; imm.hideSoftInputFromWindow(windowToken, 0)
            if (nativeTap(e.x / d, e.y / d)) relayout()
            return true
        }
        override fun onScroll(a: MotionEvent?, b: MotionEvent, dx: Float, dy: Float): Boolean {
            if (nativeScroll(b.x / d, b.y / d, dy / d)) { nativeLayout(width / d, height / d); invalidate() }
            return true
        }
        override fun onFling(a: MotionEvent?, b: MotionEvent, vx: Float, vy: Float): Boolean {
            flingPt = PointF(b.x / d, b.y / d); flingY = 0
            scroller.fling(0, 0, 0, -vy.toInt(), 0, 0, -100000, 100000)
            postInvalidateOnAnimation()
            return true
        }
    })

    init { nativeInit(script); isFocusableInTouchMode = true }

    /** Режим VM: Машина Мавки надрукувала новий кадр (викликається з її потоку). Застосовуємо в потоці інтерфейсу. */
    @Suppress("unused") // викликається з C
    fun onVmFrame() { post { if (nativeApplyFrame()) relayout() } }

    /** Машина просить сервіс (мережа, буфер, сховище, геопозиція); викликається з її потоку. */
    @Suppress("unused") // викликається з C
    fun onVmService(tag: String, kind: String, fields: String) {
        services?.handle(kind, fields) { status, body -> if (tag.isNotEmpty()) nativeReply(tag, status, body) }
    }

    private fun pushText() { fieldEvent?.let { nativeText(it, fieldText.toString()); relayout() } }

    override fun onCheckIsTextEditor() = true
    override fun onCreateInputConnection(outAttrs: android.view.inputmethod.EditorInfo): android.view.inputmethod.InputConnection {
        outAttrs.inputType = android.text.InputType.TYPE_CLASS_TEXT
        outAttrs.imeOptions = android.view.inputmethod.EditorInfo.IME_ACTION_DONE
        return object : android.view.inputmethod.BaseInputConnection(this, false) {
            override fun commitText(t: CharSequence, pos: Int): Boolean { fieldText.append(t); pushText(); return true }
            override fun setComposingText(t: CharSequence, pos: Int): Boolean = true  // без підкреслення: беремо готовий текст
            override fun deleteSurroundingText(before: Int, after: Int): Boolean {
                fieldText.setLength(maxOf(0, fieldText.length - before)); pushText(); return true
            }
            override fun sendKeyEvent(e: KeyEvent): Boolean {
                if (e.action == KeyEvent.ACTION_DOWN && e.keyCode == KeyEvent.KEYCODE_DEL && fieldText.isNotEmpty()) {
                    fieldText.setLength(fieldText.length - 1); pushText()
                }
                return true
            }
        }
    }

    private fun relayout() { nativeLayout(width / d, height / d); invalidate(); kickAnimation() }

    override fun onSizeChanged(w: Int, h: Int, ow: Int, oh: Int) { relayout() }
    override fun onTouchEvent(e: MotionEvent) = detector.onTouchEvent(e)

    override fun computeScroll() {
        if (scroller.computeScrollOffset()) {   // інерція
            val dy = scroller.currY - flingY; flingY = scroller.currY
            if (nativeScroll(flingPt.x, flingPt.y, dy / d)) { nativeLayout(width / d, height / d); invalidate() }
            else scroller.forceFinished(true)
            if (!scroller.isFinished) postInvalidateOnAnimation()
        }
    }

    override fun onDraw(c: Canvas) {
        c.drawColor(Color.BLACK)
        val cmds = nativeCommands(); val texts = nativeTexts()
        var saves = 0
        for (i in 0 until cmds.size / 9) {
            val o = i * 9; val x = cmds[o + 1] * d; val y = cmds[o + 2] * d; val w = cmds[o + 3] * d; val h = cmds[o + 4] * d
            when (cmds[o].toInt()) {
                1 -> { paint.color = cmds[o + 5].toInt(); paint.style = Paint.Style.FILL
                       val r = cmds[o + 6] * d; c.drawRoundRect(x, y, x + w, y + h, r, r, paint) }
                2 -> { paint.color = cmds[o + 5].toInt(); paint.textSize = cmds[o + 7] * d
                       paint.typeface = if (cmds[o + 8] != 0f) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
                       c.drawText(texts[i] ?: "", x, y - paint.fontMetrics.ascent, paint) }
                3 -> { c.save(); saves++; c.clipRect(x, y, x + w, y + h) }
                4 -> if (saves > 0) { c.restore(); saves-- }
            }
        }
        while (saves-- > 0) c.restore()
    }

    companion object { init { System.loadLibrary("mavkaui") } }
}
