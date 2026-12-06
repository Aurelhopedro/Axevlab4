package com.axevdigital.openmicrocosm;

import android.app.NativeActivity;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;

/**
 * NativeActivity que o raylib PLATFORM_ANDROID requer.
 * O raylib usa android_native_app_glue que cria uma thread nativa
 * e chama main() (android_main.cpp) directamente.
 * Nao precisamos de GLSurfaceView — o raylib gere a surface internamente.
 */
public class NativeRaylibActivity extends NativeActivity {

    static {
        // Carrega a biblioteca nativa antes de NativeActivity.onCreate()
        System.loadLibrary("microcosm_android");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Ecra inteiro sem barra de titulo
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN |
            WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        super.onCreate(savedInstanceState);

        // Modo imersivo
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_FULLSCREEN |
                View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        }
    }
}
