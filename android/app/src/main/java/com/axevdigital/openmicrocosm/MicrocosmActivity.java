package com.axevdigital.openmicrocosm;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.ProgressBar;
import android.widget.TextView;
import android.widget.LinearLayout;

import java.io.BufferedInputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Activity de arranque: faz o download do content pack e dos shaders/fonts/lang
 * (primeira vez) e depois lanca a android.app.NativeActivity onde o raylib corre.
 */
public class MicrocosmActivity extends Activity {

    private static final String TAG = "OpenMicrocosm";

    private static final String BASE_URL =
        "https://github.com/Aurelhopedro/Axevlab4/releases/latest/download/";

    private static final String CONTENT_PACK_URL = BASE_URL + "content-base.zip";
    private static final String SHADERS_URL       = BASE_URL + "shaders-fonts-lang.zip";

    private static final int    CONTENT_PACK_VERSION = 1;
    private static final String PREFS_NAME           = "microcosm_prefs";
    private static final String PREF_PACK_VERSION    = "content_pack_version";

    private LinearLayout loadingLayout;
    private TextView     loadingText;
    private ProgressBar  progressBar;

    private final Handler         mainHandler = new Handler(Looper.getMainLooper());
    private final ExecutorService executor    = Executors.newSingleThreadExecutor();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN |
                             WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);

        showLoadingScreen();
        executor.execute(this::checkAndDownloadContentPack);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        executor.shutdown();
    }

    // ── Ecra de loading ───────────────────────────────────────────────────────
    private void showLoadingScreen() {
        loadingLayout = new LinearLayout(this);
        loadingLayout.setOrientation(LinearLayout.VERTICAL);
        loadingLayout.setBackgroundColor(0xFF0D131E);
        loadingLayout.setGravity(android.view.Gravity.CENTER);

        loadingText = new TextView(this);
        loadingText.setText("A iniciar Open Microcosm\u2026");
        loadingText.setTextColor(0xFFEBF5F8);
        loadingText.setTextSize(18);
        loadingText.setPadding(40, 0, 40, 24);

        progressBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setIndeterminate(true);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 16);
        lp.setMargins(80, 0, 80, 0);
        progressBar.setLayoutParams(lp);

        loadingLayout.addView(loadingText);
        loadingLayout.addView(progressBar);
        setContentView(loadingLayout);
    }

    private void setLoadingMessage(String msg) {
        mainHandler.post(() -> { if (loadingText != null) loadingText.setText(msg); });
    }

    private void setDownloadProgress(int percent) {
        mainHandler.post(() -> {
            if (progressBar != null) {
                progressBar.setIndeterminate(false);
                progressBar.setMax(100);
                progressBar.setProgress(percent);
            }
        });
    }

    // ── Download / extraccao ──────────────────────────────────────────────────
    private void checkAndDownloadContentPack() {
        SharedPreferences prefs = getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE);
        int installedVersion = prefs.getInt(PREF_PACK_VERSION, 0);
        String dataDir = getFilesDir().getAbsolutePath();

        File contentDir = new File(dataDir, "assets/content/base");
        File shadersDir = new File(dataDir, "assets/shaders");
        File fontsDir   = new File(dataDir, "assets/fonts");

        boolean assetsOk = installedVersion >= CONTENT_PACK_VERSION
                        && contentDir.exists()
                        && shadersDir.exists()
                        && fontsDir.exists();

        if (assetsOk) {
            Log.i(TAG, "Todos os assets v" + installedVersion + " ja instalados.");
            launchEngine(dataDir);
            return;
        }

        try {
            if (!contentDir.exists() || installedVersion < CONTENT_PACK_VERSION) {
                setLoadingMessage("A descarregar conteudo\u2026 (~200 KB)");
                File zipFile = new File(getCacheDir(), "content-base.zip");
                downloadFile(CONTENT_PACK_URL, zipFile);
                setLoadingMessage("A extrair conteudo\u2026");
                extractZip(zipFile, new File(dataDir, "assets"));
                //noinspection ResultOfMethodCallIgnored
                zipFile.delete();
                Log.i(TAG, "content-base.zip instalado.");
            }

            if (!shadersDir.exists() || !fontsDir.exists()) {
                setLoadingMessage("A descarregar shaders e fontes\u2026");
                File zipFile = new File(getCacheDir(), "shaders-fonts-lang.zip");
                downloadFile(SHADERS_URL, zipFile);
                setLoadingMessage("A extrair shaders e fontes\u2026");
                extractZip(zipFile, new File(dataDir, "assets"));
                //noinspection ResultOfMethodCallIgnored
                zipFile.delete();
                Log.i(TAG, "shaders-fonts-lang.zip instalado.");
            }

            prefs.edit().putInt(PREF_PACK_VERSION, CONTENT_PACK_VERSION).apply();
            Log.i(TAG, "Todos os assets instalados. A lancar NativeActivity...");
            launchEngine(dataDir);

        } catch (Exception e) {
            Log.e(TAG, "Falha no download dos assets", e);
            mainHandler.post(() -> showDownloadError(e.getMessage()));
        }
    }

    private void downloadFile(String urlStr, File dest) throws Exception {
        URL url = new URL(urlStr);
        HttpURLConnection conn = (HttpURLConnection) url.openConnection();
        conn.setConnectTimeout(15000);
        conn.setReadTimeout(60000);
        conn.connect();

        int total = conn.getContentLength();
        try (InputStream  in  = new BufferedInputStream(conn.getInputStream());
             OutputStream out = new FileOutputStream(dest)) {
            byte[] buf = new byte[8192];
            int read, downloaded = 0;
            while ((read = in.read(buf)) != -1) {
                out.write(buf, 0, read);
                downloaded += read;
                if (total > 0) setDownloadProgress(downloaded * 100 / total);
            }
        } finally {
            conn.disconnect();
        }
    }

    private void extractZip(File zipFile, File destDir) throws Exception {
        destDir.mkdirs();
        try (ZipInputStream zis = new ZipInputStream(
                new BufferedInputStream(new java.io.FileInputStream(zipFile)))) {
            ZipEntry entry;
            while ((entry = zis.getNextEntry()) != null) {
                File f = new File(destDir, entry.getName());
                if (!f.getCanonicalPath().startsWith(destDir.getCanonicalPath()))
                    throw new SecurityException("Zip-slip: " + entry.getName());
                if (entry.isDirectory()) {
                    //noinspection ResultOfMethodCallIgnored
                    f.mkdirs();
                } else {
                    //noinspection ResultOfMethodCallIgnored
                    f.getParentFile().mkdirs();
                    try (FileOutputStream fos = new FileOutputStream(f)) {
                        byte[] buf = new byte[8192];
                        int len;
                        while ((len = zis.read(buf)) != -1) fos.write(buf, 0, len);
                    }
                }
                zis.closeEntry();
            }
        }
    }

    private void showDownloadError(String msg) {
        new AlertDialog.Builder(this)
            .setTitle("Sem conteudo")
            .setMessage("Nao foi possivel descarregar os assets do laboratorio.\n\n"
                        + msg + "\n\nVerifica a ligacao a internet e tenta de novo.")
            .setPositiveButton("Tentar de novo",
                (d, w) -> executor.execute(this::checkAndDownloadContentPack))
            .setNegativeButton("Sair", (d, w) -> finish())
            .setCancelable(false)
            .show();
    }

    // ── Lancar NativeActivity do raylib ───────────────────────────────────────
    private void launchEngine(String dataDir) {
        mainHandler.post(() -> {
            setLoadingMessage("A carregar motor\u2026");

            Log.i(TAG, "dataDir=" + dataDir);
            Log.i(TAG, "shaders existe: " + new File(dataDir, "assets/shaders").exists());
            Log.i(TAG, "fonts existe: "   + new File(dataDir, "assets/fonts").exists());
            Log.i(TAG, "content existe: " + new File(dataDir, "assets/content").exists());

            // Passa dataDir como variavel de ambiente via Intent
            // A NativeActivity standard nao tem um onCreate Java para interceptar,
            // mas o android_main.cpp le MICROCOSM_DATA_DIR via getenv() depois de setenv()
            // ser chamado no JNI — aqui usamos um approach diferente:
            // escrevemos o dataDir num ficheiro de configuracao que o main() le.
            try {
                File configFile = new File(dataDir, "microcosm_data_dir.txt");
                try (java.io.FileWriter fw = new java.io.FileWriter(configFile)) {
                    fw.write(dataDir);
                }
                Log.i(TAG, "Config escrita: " + configFile.getAbsolutePath());
            } catch (Exception e) {
                Log.e(TAG, "Erro ao escrever config: " + e.getMessage());
            }

            // Lanca a android.app.NativeActivity padrao — o raylib gere-a internamente
            Intent intent = new Intent(this, android.app.NativeActivity.class);
            startActivity(intent);
            finish();
        });
    }
}
