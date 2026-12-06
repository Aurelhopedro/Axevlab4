// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo do Open Microcosm para Android.
// Liga ao motor biosim (struct App) via raylib PLATFORM_ANDROID.
// Os assets descarregados ficam em dataDir/assets/ (definido pela MicrocosmActivity via JNI).

#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>

#include <raylib.h>

#include <string>
#include <cstdio>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// Path definido em runtime pela MicrocosmActivity antes de InitWindow
static std::string g_data_dir;

// ── JNI — chamado pela MicrocosmActivity.launchEngine() ──────────────────────
extern "C" {

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeSetActivity(
    JNIEnv* env, jclass /*cls*/,
    jobject /*activity*/, jobject /*asset_manager*/, jstring data_dir_jstr)
{
    const char* s = env->GetStringUTFChars(data_dir_jstr, nullptr);
    g_data_dir = s ? s : "";
    env->ReleaseStringUTFChars(data_dir_jstr, s);
    LOGI("nativeSetActivity: dataDir = %s", g_data_dir.c_str());
}

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativePause(
    JNIEnv*, jclass) {}

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeResume(
    JNIEnv*, jclass) {}

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeDestroy(
    JNIEnv*, jclass) { CloseWindow(); }

} // extern "C"

// ── main ─────────────────────────────────────────────────────────────────────
// raylib PLATFORM_ANDROID define android_main() internamente e chama main().
int main(int /*argc*/, char** /*argv*/)
{
    if (g_data_dir.empty()) {
        g_data_dir = "/data/data/com.axevdigital.openmicrocosm/files";
        LOGE("dataDir nao definido — usando fallback");
    }

    // Definir a raiz de assets para o paths.cpp poder resolver assetPath()
    // O motor usa assetPath("content/base/beings/...") etc.
    // Em Android: g_data_dir/assets/ contem o content descarregado
    // Os shaders/fonts/lang vem do APK via AssetManager do raylib automaticamente
#ifdef BIO_ANDROID
    bio::paths::set_data_root(g_data_dir + "/assets");
#endif

    LOGI("Iniciando Open Microcosm — data_root=%s/assets", g_data_dir.c_str());

    InitWindow(0, 0, "Open Microcosm");
    SetTargetFPS(60);

    // Loop simples de etapa 1 enquanto o App completo nao esta portado para Android
    // TODO: substituir por App app; app.run(); quando o porte estiver completo
    while (!WindowShouldClose()) {
        const int w = GetScreenWidth();
        const int h = GetScreenHeight();
        const int unit = (h > 0) ? h / 22 : 20;

        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        DrawText("Open Microcosm", unit, unit,       unit * 2, {235, 245, 248, 255});
        DrawText("Motor carregado — a iniciar...",   unit, unit * 4, unit, {90, 190, 205, 255});

        char line[128];
        std::snprintf(line, sizeof line,
            "Tela %d x %d   %d FPS   data: %s",
            w, h, GetFPS(), g_data_dir.c_str());
        DrawText(line, unit, unit * 6, unit / 2 + 4, {150, 160, 170, 255});

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
