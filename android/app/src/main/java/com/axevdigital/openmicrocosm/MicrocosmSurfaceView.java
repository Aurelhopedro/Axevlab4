package com.axevdigital.openmicrocosm;

import android.content.Context;
import android.opengl.GLSurfaceView;

// SurfaceView usada pelo raylib PLATFORM_ANDROID.
// O raylib gere o loop de render internamente via android_main/native_app_glue.
// Usamos ES 2.0 para corresponder ao OPENGL_VERSION="ES 2.0" do CMakeLists.txt.
public class MicrocosmSurfaceView extends GLSurfaceView {

    public MicrocosmSurfaceView(Context context) {
        super(context);
        setEGLContextClientVersion(2);          // OpenGL ES 2.0 — alinhado com CMakeLists.txt
        setPreserveEGLContextOnPause(true);
    }
}
