// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo do Open Microcosm para Android.
// Liga o motor biosim completo via raylib PLATFORM_ANDROID.
// Os assets são lidos de dataDir/assets/ (descarregados pós-instalação)
// ou fallback para a pasta assets/ dentro do APK (shaders, fonts, lang).

#include <raylib.h>
#include <android/log.h>

#include <cstdio>
#include <cstring>
#include <string>

// Motor principal — exposto por biosim
#include "app/app.hpp"
#include "core/paths.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// dataDir é preenchido pela MicrocosmActivity via JNI antes de InitWindow
static std::string g_data_dir;

extern "C" {

// Chamado pela MicrocosmActivity.launchEngine() antes de criar a SurfaceView
JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeSetActivity(
    JNIEnv* env, jclass /*cls*/,
    jobject activity, jobject asset_manager, jstring data_dir_jstr)
{
    const char* data_dir_cstr = env->GetStringUTFChars(data_dir_jstr, nullptr);
    g_data_dir = data_dir_cstr;
    env->ReleaseStringUTFChars(data_dir_jstr, data_dir_cstr);

    // Registar o AssetManager do Android no raylib para que ele consiga
    // abrir ficheiros da pasta assets/ do APK (shaders, fonts, lang)
    SetAssetManager(asset_manager);        // raylib 5.5 Android API

    LOGI("dataDir = %s", g_data_dir.c_str());
}

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativePause(
    JNIEnv*, jclass) { /* raylib trata automaticamente */ }

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeResume(
    JNIEnv*, jclass) { /* raylib trata automaticamente */ }

JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeDestroy(
    JNIEnv*, jclass) { CloseWindow(); }

} // extern "C"

// ── main ────────────────────────────────────────────────────────────────────
// raylib PLATFORM_ANDROID define android_main() internamente e chama main().
int main(int /*argc*/, char** /*argv*/)
{
    // O dataDir pode ainda não estar definido se o JNI não foi chamado;
    // usamos um fallback seguro para o diretório de trabalho do processo.
    if (g_data_dir.empty()) {
        LOGE("dataDir não definido — usando fallback /data/data");
        g_data_dir = "/data/data/com.axevdigital.openmicrocosm/files";
    }

    // Configurar os paths do motor ANTES de InitWindow
    // assets do APK  → raylib lê via AssetManager (shaders, fonts, lang)
    // assets de dados → g_data_dir/assets/content/ (descarregados)
    bio::paths::set_data_root(g_data_dir + "/assets");

    LOGI("Iniciando Open Microcosm — data_root=%s", (g_data_dir + "/assets").c_str());

    InitWindow(0, 0, "Open Microcosm");
    SetTargetFPS(60);

    // Lançar o loop principal do motor
    try {
        bio::App app;
        app.run();          // loop interno com WindowShouldClose()
    } catch (const std::exception& ex) {
        LOGE("Excepção não tratada: %s", ex.what());
    } catch (...) {
        LOGE("Excepção desconhecida no motor");
    }

    CloseWindow();
    return 0;
}
