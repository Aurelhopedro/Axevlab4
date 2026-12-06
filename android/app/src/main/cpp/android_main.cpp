// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib usa android_native_app_glue internamente: a NativeActivity cria
// uma thread nativa e chama main() directamente.
// NAO incluir android_native_app_glue.h — o raylib ja o inclui internamente
// e expoe GetAndroidApp() via raylib.h.

#include <raylib.h>
#include <android/log.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

static std::string get_data_dir()
{
    // GetAndroidApp()->activity->internalDataPath = /data/data/<pkg>/files
    struct android_app* app = GetAndroidApp();
    if (app && app->activity && app->activity->internalDataPath)
        return std::string(app->activity->internalDataPath);
    return "/data/data/com.axevdigital.openmicrocosm/files";
}

int main(int /*argc*/, char** /*argv*/)
{
    std::string data_dir = get_data_dir();
    LOGI("main(): dataDir = %s", data_dir.c_str());

#if defined(BIO_ANDROID)
    bio::paths::set_data_root(data_dir + "/assets");
#endif

    InitWindow(0, 0, "Open Microcosm");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        const int w    = GetScreenWidth();
        const int h    = GetScreenHeight();
        const int unit = std::max(14, h > 0 ? h / 22 : 20);

        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        DrawText("Open Microcosm",           unit, unit,     unit * 2, {235, 245, 248, 255});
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
