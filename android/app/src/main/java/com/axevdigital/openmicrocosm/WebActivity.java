package com.axevdigital.openmicrocosm;

import android.app.Activity;
import android.os.Bundle;
import android.util.Base64;
import android.view.Window;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/**
 * Ecra do simulador: um WebView com a interface (HTML/JS) + o motor nativo.
 *
 * A interface vem de:
 *  - UI_URL (se definido, p.ex. um site na Vercel), com fallback automatico para
 *  - a copia incluida na app (assets/index.html, que vem da pasta ui/ do repo).
 * Assim da para mudar botoes e textos sem recompilar a app: basta publicar o site.
 */
public class WebActivity extends Activity {

    /** Endereco da interface hospedada (Vercel). Vazio = usar so a copia local. */
    private static final String UI_URL = "";
    private static final String LOCAL_URL = "file:///android_asset/index.html";

    private WebView web;
    private boolean usingRemote = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN |
                             WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        Engine.nativeStart(getFilesDir().getAbsolutePath());

        web = new WebView(this);
        web.setBackgroundColor(0xFF0D131E);
        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setAllowFileAccess(true);
        web.addJavascriptInterface(new Bridge(), "Android");
        web.setWebViewClient(new WebViewClient() {
            @Override
            public void onReceivedError(WebView v, WebResourceRequest r, WebResourceError e) {
                if (r.isForMainFrame() && usingRemote) {
                    usingRemote = false;
                    v.loadUrl(LOCAL_URL);
                }
            }

            @Override
            public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r) {
                String u = r.getUrl().toString();
                boolean ok = u.startsWith("file:///android_asset/")
                          || (!UI_URL.isEmpty() && u.startsWith(UI_URL));
                return !ok; // bloqueia navegacao para fora
            }
        });
        setContentView(web);

        if (UI_URL.isEmpty()) {
            web.loadUrl(LOCAL_URL);
        } else {
            usingRemote = true;
            web.loadUrl(UI_URL);
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        web.onPause();
        Engine.nativeSetPaused(true);
    }

    @Override
    protected void onResume() {
        super.onResume();
        web.onResume();
        Engine.nativeSetPaused(false);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        web.removeJavascriptInterface("Android");
        Engine.nativeStop();
    }

    /** Funcoes chamadas pelo JavaScript (window.Android.*). */
    private static final class Bridge {
        private long lastSeq = -1;

        /** Frame novo em base64 (floats little-endian), "" se nao ha novidade, "ERR:..." se falhou. */
        @JavascriptInterface
        public String frame() {
            String err = Engine.nativeError();
            if (err != null && !err.isEmpty()) return "ERR:" + err;
            float[] a = Engine.nativeFrame();
            if (a == null || a.length < 10) return "";
            long seq = (long) a[1];
            if (seq == lastSeq) return "";
            lastSeq = seq;
            ByteBuffer bb = ByteBuffer.allocate(a.length * 4).order(ByteOrder.LITTLE_ENDIAN);
            bb.asFloatBuffer().put(a);
            return Base64.encodeToString(bb.array(), Base64.NO_WRAP);
        }

        @JavascriptInterface
        public String cmd(String c) {
            String r = Engine.nativeCommand(c);
            return r == null ? "" : r;
        }
    }
}
