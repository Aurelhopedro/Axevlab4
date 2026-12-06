// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib (PLATFORM_ANDROID) redefine main() como android_main e gere
// a NativeActivity + surface internamente via android_native_app_glue.
// NAO usar GetAndroidApp() — nao existe no raylib 5.5.
// O dataDir e obtido via getFilesDir() passado como variavel de ambiente
// pela MicrocosmActivity antes de lancar a NativeRaylibActivity.

#include <raylib.h>
#include <android/log.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

int main(int /*argc*/, char** /*argv*/)
{
    // O dataDir e passado pela MicrocosmActivity via variavel de ambiente
    // antes de iniciar a NativeRaylibActivity.
    const char* env_dir = std::getenv("MICROCOSM_DATA_DIR");
    std::string data_dir = env_dir ? env_dir
                                   : "/data/data/com.axevdigital.openmicrocosm/files";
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
