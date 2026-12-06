package com.axevdigital.openmicrocosm;

import android.content.Context;
import android.opengl.GLSurfaceView;

// SurfaceView usada pelo raylib PLATFORM_ANDROID.
// O raylib gere o loop de render internamente via android_main/native_app_glue —
// não usamos callbacks GL separados nem nativos de toque aqui.
// O toque é tratado pelo raylib directamente via ANativeActivity.
public class MicrocosmSurfaceView extends GLSurfaceView {

    public MicrocosmSurfaceView(Context context) {
        super(context);
        setEGLContextClientVersion(3);          // OpenGL ES 3.0
        setPreserveEGLContextOnPause(true);     // não perder contexto ao pausar
    }
}
