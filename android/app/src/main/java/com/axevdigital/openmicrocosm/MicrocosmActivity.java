package com.axevdigital.openmicrocosm;

import android.app.Activity;
import android.content.res.AssetManager;
import android.os.Bundle;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;

public class MicrocosmActivity extends Activity {

    static {
        System.loadLibrary("microcosm_android");
    }

    private static AssetManager assetManager;

    // Renomeado de getAssets() para evitar conflito com Activity.getAssets()
    public static AssetManager getAssetManager() {
        return assetManager;
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // Fullscreen imersivo
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN |
                             WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);

        assetManager = getAssets();

        // Passa o AssetManager e o data dir para o motor nativo
        nativeSetActivity(this, assetManager, getFilesDir().getAbsolutePath());

        // Cria a surface view e inicia o loop nativo
        MicrocosmSurfaceView view = new MicrocosmSurfaceView(this);
        setContentView(view);
    }

    @Override
    protected void onPause() {
        super.onPause();
        nativePause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        nativeResume();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        nativeDestroy();
    }

    // JNI nativo
    public static native void nativeSetActivity(Activity activity, AssetManager am, String dataDir);
    public static native void nativePause();
    public static native void nativeResume();
    public static native void nativeDestroy();
}
