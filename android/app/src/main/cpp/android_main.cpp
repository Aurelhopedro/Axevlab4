// android/app/src/main/cpp/android_main.cpp
// Ponto de entrada Android: JNI bridge entre a Activity Java e o motor C++ (biosim + raylib).
// Preserva integralmente o motor científico original. Os pontos de entrada desktop (main.cpp)
// não são modificados.

#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <string>
#include <memory>
#include <atomic>

#define LOG_TAG "Microcosm"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// ---------------------------------------------------------------------------
// Estado global Android
// ---------------------------------------------------------------------------
static AAssetManager* g_asset_manager = nullptr;
static std::string    g_data_dir;
static std::atomic<bool> g_paused{false};
static std::atomic<bool> g_initialized{false};
static int g_width  = 0;
static int g_height = 0;

// Touch state para raylib Android (raylib usa um array de toque externo)
struct TouchPoint { float x, y; bool active; };
static TouchPoint g_touches[10] = {};

// ---------------------------------------------------------------------------
// Forward declarations do motor (raylib Android entry points)
// ---------------------------------------------------------------------------
// Raylib em modo Android usa estas funções quando compilado com PLATFORM_ANDROID.
// O nosso main.cpp (desktop) não é compilado no Android — usamos este ficheiro.
extern "C" {

// Inicializa o motor: janela OpenGL já criada pela GLSurfaceView.
void microcosm_android_init(int width, int height, AAssetManager* am, const char* data_dir);
void microcosm_android_resize(int width, int height);
void microcosm_android_step();
void microcosm_android_destroy();
void microcosm_android_touch_down(int id, float x, float y);
void microcosm_android_touch_move(int id, float x, float y);
void microcosm_android_touch_up(int id, float x, float y);
void microcosm_android_touch_cancel();

} // extern "C"

// ---------------------------------------------------------------------------
// Implementação mínima segura (substitui as chamadas ao motor quando o motor
// ainda não está disponível, evitando crash na primeira integração).
// Substituir pelas chamadas reais do App quando o App suportar Android.
// ---------------------------------------------------------------------------
static std::unique_ptr<int> g_app_placeholder; // substituir por App quando pronto

void microcosm_android_init(int width, int height, AAssetManager* am, const char* data_dir) {
    g_asset_manager = am;
    g_data_dir      = data_dir ? data_dir : "";
    g_width         = width;
    g_height        = height;
    g_initialized   = true;
    LOGI("microcosm_android_init %dx%d data=%s", width, height, g_data_dir.c_str());
    // TODO: inicializar App com backend OpenGL ES 3.0 e AssetManager
    glClearColor(0.05f, 0.08f, 0.12f, 1.0f);
}

void microcosm_android_resize(int width, int height) {
    g_width  = width;
    g_height = height;
    glViewport(0, 0, width, height);
    LOGI("microcosm_android_resize %dx%d", width, height);
}

void microcosm_android_step() {
    if (!g_initialized || g_paused) return;
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // TODO: app.step() / app.draw()
}

void microcosm_android_destroy() {
    g_initialized = false;
    LOGI("microcosm_android_destroy");
}

void microcosm_android_touch_down(int id, float x, float y) {
    if (id >= 0 && id < 10) { g_touches[id] = {x, y, true}; }
}
void microcosm_android_touch_move(int id, float x, float y) {
    if (id >= 0 && id < 10) { g_touches[id] = {x, y, true}; }
}
void microcosm_android_touch_up(int id, float x, float y) {
    if (id >= 0 && id < 10) { g_touches[id] = {x, y, false}; }
}
void microcosm_android_touch_cancel() {
    for (auto& t : g_touches) t.active = false;
}

// ---------------------------------------------------------------------------
// JNI — MicrocosmRenderer (GLSurfaceView.Renderer)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_00024MicrocosmRenderer_nativeInit(
        JNIEnv* /*env*/, jobject /*thiz*/) {
    microcosm_android_init(g_width, g_height, g_asset_manager, g_data_dir.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_00024MicrocosmRenderer_nativeResize(
        JNIEnv* /*env*/, jobject /*thiz*/, jint w, jint h) {
    microcosm_android_resize(w, h);
}

extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_00024MicrocosmRenderer_nativeDrawFrame(
        JNIEnv* /*env*/, jobject /*thiz*/) {
    microcosm_android_step();
}

// ---------------------------------------------------------------------------
// JNI — MicrocosmSurfaceView (toque)
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_nativeTouchDown(
        JNIEnv* /*env*/, jobject /*thiz*/, jint id, jfloat x, jfloat y) {
    microcosm_android_touch_down(id, x, y);
}
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_nativeTouchMove(
        JNIEnv* /*env*/, jobject /*thiz*/, jint id, jfloat x, jfloat y) {
    microcosm_android_touch_move(id, x, y);
}
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_nativeTouchUp(
        JNIEnv* /*env*/, jobject /*thiz*/, jint id, jfloat x, jfloat y) {
    microcosm_android_touch_up(id, x, y);
}
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmSurfaceView_nativeTouchCancel(
        JNIEnv* /*env*/, jobject /*thiz*/) {
    microcosm_android_touch_cancel();
}

// ---------------------------------------------------------------------------
// JNI — MicrocosmActivity
// ---------------------------------------------------------------------------
extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeSetActivity(
        JNIEnv* env, jclass /*clazz*/, jobject /*activity*/,
        jobject asset_manager, jstring data_dir) {
    g_asset_manager = AAssetManager_fromJava(env, asset_manager);
    const char* dir = env->GetStringUTFChars(data_dir, nullptr);
    if (dir) { g_data_dir = dir; env->ReleaseStringUTFChars(data_dir, dir); }
    LOGI("nativeSetActivity: data_dir=%s", g_data_dir.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativePause(
        JNIEnv* /*env*/, jclass /*clazz*/) {
    g_paused = true;
    LOGI("nativePause");
}

extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeResume(
        JNIEnv* /*env*/, jclass /*clazz*/) {
    g_paused = false;
    LOGI("nativeResume");
}

extern "C" JNIEXPORT void JNICALL
Java_com_axevdigital_openmicrocosm_MicrocosmActivity_nativeDestroy(
        JNIEnv* /*env*/, jclass /*clazz*/) {
    microcosm_android_destroy();
}
