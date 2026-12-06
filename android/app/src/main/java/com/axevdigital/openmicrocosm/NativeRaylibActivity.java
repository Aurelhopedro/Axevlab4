package com.axevdigital.openmicrocosm;

import android.app.NativeActivity;
import android.content.Intent;
import android.os.Bundle;
import android.util.Log;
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

    private static final String TAG = "OpenMicrocosm";
    private static boolean libraryLoaded = false;

    static {
        try {
            System.loadLibrary("microcosm_android");
            libraryLoaded = true;
            Log.i("OpenMicrocosm", "microcosm_android.so carregado com sucesso");
        } catch (UnsatisfiedLinkError e) {
            Log.e("OpenMicrocosm", "ERRO ao carregar microcosm_android.so: " + e.getMessage());
        } catch (Throwable t) {
            Log.e("OpenMicrocosm", "ERRO inesperado ao carregar .so: " + t.getMessage());
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        Log.i(TAG, "NativeRaylibActivity.onCreate() — libraryLoaded=" + libraryLoaded);

        if (!libraryLoaded) {
            Log.e(TAG, "Biblioteca nao carregada — abortando NativeRaylibActivity");
            finish();
            return;
        }

        // Ler dataDir do Intent antes de super.onCreate() iniciar o main() nativo
        Intent intent = getIntent();
        if (intent != null && intent.hasExtra("MICROCOSM_DATA_DIR")) {
            String dataDir = intent.getStringExtra("MICROCOSM_DATA_DIR");
            if (dataDir != null) {
                Log.i(TAG, "MICROCOSM_DATA_DIR = " + dataDir);
                setEnv("MICROCOSM_DATA_DIR", dataDir);
            }
        } else {
            Log.w(TAG, "MICROCOSM_DATA_DIR nao recebido no Intent!");
        }

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN |
            WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        try {
            Log.i(TAG, "A chamar super.onCreate()...");
            super.onCreate(savedInstanceState);
            Log.i(TAG, "super.onCreate() concluido");
        } catch (Throwable t) {
            Log.e(TAG, "CRASH em super.onCreate(): " + t.getMessage());
            finish();
            return;
        }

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
