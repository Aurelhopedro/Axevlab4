package com.axevdigital.openmicrocosm;

/**
 * Ponte JNI para o motor biosim (libmicrocosm_android.so).
 * O motor corre numa thread nativa propria; a interface (WebView) fala com ele por aqui.
 */
public final class Engine {
    static {
        System.loadLibrary("microcosm_android");
    }

    private Engine() {}

    /** Arranca a thread de simulacao (idempotente). dataDir = getFilesDir(). */
    public static native void nativeStart(String dataDir);

    /** Para a simulacao e espera pela thread. */
    public static native void nativeStop();

    /** Pausa do sistema (app em segundo plano), independente da pausa do utilizador. */
    public static native void nativeSetPaused(boolean paused);

    /** Ultimo frame (floats empacotados) ou null se ainda nao existe. */
    public static native float[] nativeFrame();

    /** Mensagem de erro do motor, ou "" se esta tudo bem. */
    public static native String nativeError();

    /** Executa um comando de texto no motor e devolve JSON. */
    public static native String nativeCommand(String cmd);
}
