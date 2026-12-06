// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib (PLATFORM_ANDROID) redefine main() como android_main e gere
// a NativeActivity + surface internamente via android_native_app_glue.

#include <raylib.h>
#include <android/log.h>
#include <android/native_activity.h>

#include "core/paths.hpp"

#include <string>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <algorithm>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// A NativeActivity procura ANativeActivity_onCreate na .so via dlsym.
// Como o raylib/native_app_glue vem de uma biblioteca ESTATICA, o linker
// descarta esse simbolo se ninguem o referenciar (a flag -u do CMake do raylib
// nao se propaga para o nosso alvo). Esta referencia forca-o a ficar na .so.
__attribute__((used))
static void (*const kKeepNativeActivityOnCreate)(ANativeActivity*, void*, size_t) =
    &ANativeActivity_onCreate;

// Ler dataDir do ficheiro de config escrito pela MicrocosmActivity.
// O raylib expoe GetAndroidApp() mas so apos InitWindow — usamos o ficheiro.
// O internalDataPath e /data/data/<package>/files, identico ao getFilesDir() Java.
static std::string resolveDataDir() {
    // Caminho canonico do package (sem depender do android_app no arranque)
    const std::string base = "/data/data/com.axevdigital.openmicrocosm/files";

    // Tentar ler ficheiro de config escrito pela MicrocosmActivity
    std::ifstream f(base + "/microcosm_data_dir.txt");
    if (f.is_open()) {
        std::string dir;
        std::getline(f, dir);
        if (!dir.empty()) {
            LOGI("dataDir lido do config: %s", dir.c_str());
            return dir;
        }
    }

    LOGI("config nao encontrado, usando base: %s", base.c_str());
    return base;
}

// ── main: chamado pelo raylib/android_native_app_glue numa thread nativa ──────
int main(int /*argc*/, char** /*argv*/)
{
    LOGI("main() iniciado");

    std::string data_dir = resolveDataDir();
    LOGI("dataDir = %s", data_dir.c_str());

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
