// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib (PLATFORM_ANDROID) redefine main() como android_main e gere
// a NativeActivity + surface internamente via android_native_app_glue.

#include <raylib.h>
#include <android/log.h>
#include <android_native_app_glue.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// Ler dataDir do ficheiro de config escrito pela MicrocosmActivity
static std::string readDataDir(struct android_app* app) {
    // Tentar via internal storage do processo (mesmo package)
    // O caminho padrao e /data/data/<package>/files
    const char* internal = nullptr;
    if (app && app->activity && app->activity->internalDataPath) {
        internal = app->activity->internalDataPath;
    }

    if (internal) {
        // Tentar ler o ficheiro de config
        std::string configPath = std::string(internal) + "/microcosm_data_dir.txt";
        std::ifstream f(configPath);
        if (f.is_open()) {
            std::string dir;
            std::getline(f, dir);
            if (!dir.empty()) {
                LOGI("dataDir lido do ficheiro de config: %s", dir.c_str());
                return dir;
            }
        }
        // Se nao existe ficheiro, usar o internalDataPath directamente
        LOGI("Ficheiro de config nao encontrado, usando internalDataPath: %s", internal);
        return std::string(internal);
    }

    // Fallback
    const std::string fallback = "/data/data/com.axevdigital.openmicrocosm/files";
    LOGI("internalDataPath nulo, usando fallback: %s", fallback.c_str());
    return fallback;
}

// ── main: chamado pelo raylib/android_native_app_glue numa thread nativa ──────
int main(int /*argc*/, char** /*argv*/)
{
    LOGI("main() iniciado");

    // Obter o android_app do raylib (definido internamente pelo raylib para Android)
    // O raylib expoe o ponteiro via GetAndroidApp()
    struct android_app* app = GetAndroidApp();

    std::string data_dir = readDataDir(app);
    LOGI("main(): dataDir = %s", data_dir.c_str());

#if defined(BIO_ANDROID)
    bio::paths::set_data_root(data_dir + "/assets");
    LOGI("asset root = %s/assets", data_dir.c_str());
#endif

    InitWindow(0, 0, "Open Microcosm");
    LOGI("InitWindow concluido");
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
