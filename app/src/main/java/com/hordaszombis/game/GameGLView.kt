package com.hordaszombis.game

import android.content.Context
import android.opengl.GLSurfaceView
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class GameGLView(context: Context) : GLSurfaceView(context) {

    var touchEnabled: Boolean = false
    private var lastTouchX: Float = 0f
    private var dragging: Boolean = false

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 24, 0)
        preserveEGLContextOnPause = true

        setRenderer(object : Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                NativeBridge.nativeOnSurfaceCreated()
            }

            override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                NativeBridge.nativeOnSurfaceChanged(width, height)
            }

            override fun onDrawFrame(gl: GL10?) {
                NativeBridge.nativeRenderFrame()
            }
        })
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (!touchEnabled) return false
        val w = width.coerceAtLeast(1).toFloat()
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                lastTouchX = event.x
                dragging = true
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (dragging) {
                    val dx = (event.x - lastTouchX) / w
                    lastTouchX = event.x
                    // Invert X because camera looks along +Z so screen-right maps to world -X!
                    NativeBridge.nativeAddDragDeltaX(-dx * 1.35f)
                }
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                dragging = false
                return true
            }
        }
        return super.onTouchEvent(event)
    }
}
