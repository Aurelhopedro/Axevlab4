package com.axevdigital.openmicrocosm;

import android.content.Context;
import android.opengl.GLSurfaceView;
import android.view.MotionEvent;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class MicrocosmSurfaceView extends GLSurfaceView {

    public MicrocosmSurfaceView(Context context) {
        super(context);
        setEGLContextClientVersion(3);
        setPreserveEGLContextOnPause(true);
        setRenderer(new MicrocosmRenderer());
        setRenderMode(RENDERMODE_CONTINUOUSLY);
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        int pointerIndex = event.getActionIndex();
        int pointerId = event.getPointerId(pointerIndex);
        float x = event.getX(pointerIndex);
        float y = event.getY(pointerIndex);

        switch (action) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                nativeTouchDown(pointerId, x, y);
                break;
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < event.getPointerCount(); i++) {
                    nativeTouchMove(event.getPointerId(i), event.getX(i), event.getY(i));
                }
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                nativeTouchUp(pointerId, x, y);
                break;
            case MotionEvent.ACTION_CANCEL:
                nativeTouchCancel();
                break;
        }
        return true;
    }

    private static native void nativeTouchDown(int id, float x, float y);
    private static native void nativeTouchMove(int id, float x, float y);
    private static native void nativeTouchUp(int id, float x, float y);
    private static native void nativeTouchCancel();

    static class MicrocosmRenderer implements Renderer {
        @Override
        public void onSurfaceCreated(GL10 gl, EGLConfig config) {
            nativeInit();
        }

        @Override
        public void onSurfaceChanged(GL10 gl, int width, int height) {
            nativeResize(width, height);
        }

        @Override
        public void onDrawFrame(GL10 gl) {
            nativeDrawFrame();
        }

        private static native void nativeInit();
        private static native void nativeResize(int w, int h);
        private static native void nativeDrawFrame();
    }
}
