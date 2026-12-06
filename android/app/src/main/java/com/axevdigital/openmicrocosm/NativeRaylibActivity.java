package com.axevdigital.openmicrocosm;

import android.app.NativeActivity;
import android.content.Intent;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;

/**
 * NativeActivity requerida pelo raylib PLATFORM_ANDROID.
 * O raylib usa android_native_app_glue e chama main() numa thread nativa.
 * Le o dataDir do Intent e define-o como variavel de ambiente
 * para que o main() nativo o possa ler via getenv("MICROCOSM_DATA_DIR").
 */
public class NativeRaylibActivity extends NativeActivity {

    static {
        System.loadLibrary("microcosm_android");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // Ler dataDir do Intent antes de super.onCreate() iniciar o main() nativo
        Intent intent = getIntent();
        if (intent != null && intent.hasExtra("MICROCOSM_DATA_DIR")) {
            String dataDir = intent.getStringExtra("MICROCOSM_DATA_DIR");
            if (dataDir != null) {
                setEnv("MICROCOSM_DATA_DIR", dataDir);
            }
        }

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN |
            WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        super.onCreate(savedInstanceState);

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

    // Define variavel de ambiente no processo via JNI nativa
    private static native void setEnv(String name, String value);
}
