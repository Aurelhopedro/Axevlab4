// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib usa android_native_app_glue: a NativeActivity cria uma thread
// nativa e chama main() (definido como android_main internamente pelo raylib).
// NAO precisamos de JNI manual — o raylib gere a surface e o loop GL.

#include <raylib.h>
#include <android/log.h>
#include <android_native_app_glue.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <algorithm>
#include <cstring>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// Obter o dataDir a partir do Intent extra "data_dir" ou usar fallback
static std::string get_data_dir(struct android_app* app)
{
    // Fallback: directorio interno da app
    if (app->activity && app->activity->internalDataPath) {
        // internalDataPath = /data/data/<pkg>/files
        return std::string(app->activity->internalDataPath);
    }
    return "/data/data/com.axevdigital.openmicrocosm/files";
}

// Ponto de entrada chamado pelo raylib/android_native_app_glue
// O raylib define android_main e chama main() internamente.
int main(int /*argc*/, char** /*argv*/)
{
    // O raylib ja inicializou o android_app — obtemos via GetAndroidApp()
    struct android_app* app = GetAndroidApp();

    std::string data_dir = get_data_dir(app);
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

        DrawText("Open Microcosm",           unit, unit,      unit * 2, {235, 245, 248, 255});
        DrawText("Motor iniciado com exito", unit, unit * 4,  unit,     {90, 190, 205, 255});

        char line[256];
        std::snprintf(line, sizeof line,
            "Tela: %d x %d  |  %d FPS", w, h, GetFPS());
        DrawText(line, unit, unit * 6, unit, {150, 160, 170, 255});

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
