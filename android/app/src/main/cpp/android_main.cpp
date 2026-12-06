// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo — raylib PLATFORM_ANDROID chama main() internamente.
// Os JNI da MicrocosmActivity ficam aqui para definir o dataDir antes de InitWindow.

#include <jni.h>
#include <android/log.h>
#include <raylib.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

static std::string g_data_dir;

// ── JNI ──────────────────────────────────────────────────────────────────────
extern "C" {

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeSetActivity(
    JNIEnv* env, jclass /*cls*/,
    jobject /*activity*/, jobject /*asset_manager*/, jstring data_dir_jstr)
{
    const char* s = env->GetStringUTFChars(data_dir_jstr, nullptr);
    g_data_dir = s ? s : "";
    env->ReleaseStringUTFChars(data_dir_jstr, s);

#if defined(BIO_ANDROID)
    bio::paths::set_data_root(g_data_dir + "/assets");
#endif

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
int main(int /*argc*/, char** /*argv*/)
{
    if (g_data_dir.empty()) {
        g_data_dir = "/data/data/com.axevdigital.openmicrocosm/files";
        LOGE("dataDir nao definido — usando fallback");
#if defined(BIO_ANDROID)
        bio::paths::set_data_root(g_data_dir + "/assets");
#endif
    }

    LOGI("InitWindow — data=%s", g_data_dir.c_str());
    InitWindow(0, 0, "Open Microcosm");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        const int w    = GetScreenWidth();
        const int h    = GetScreenHeight();
        const int unit = std::max(14, h > 0 ? h / 22 : 20);

        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        DrawText("Open Microcosm",         unit, unit,      unit * 2, {235, 245, 248, 255});
        DrawText("Motor iniciado com exito", unit, unit * 4, unit,     {90, 190, 205, 255});

        char line[256];
        std::snprintf(line, sizeof line,
            "Tela: %d x %d  |  %d FPS", w, h, GetFPS());
        DrawText(line, unit, unit * 6, unit, {150, 160, 170, 255});

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
