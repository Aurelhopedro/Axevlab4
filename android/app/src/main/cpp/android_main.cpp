// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib (PLATFORM_ANDROID) redefine main() como android_main e gere
// a NativeActivity + surface internamente via android_native_app_glue.
//
// Fase actual: liga o motor biosim (World + Run) a um loop raylib simples.
// Desenha a placa de Petri e os contornos das celulas com primitivas raylib (ES 2.0),
// sem ImGui nem o Renderer do desktop (que usam GL 3.3+/4.3).
// Toque: 1 dedo arrasta a vista, 2 dedos fazem zoom (pinch).

// NOTA: os headers do biosim vao ANTES do raylib (o raylib define macros como RED/GREEN/PI).
#include "core/paths.hpp"
#include "game/run.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <android/log.h>
#include <android/native_activity.h>

#include <raylib.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "OpenMicrocosm", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "OpenMicrocosm", __VA_ARGS__)

// O biosim chama omp_get_max_threads / omp_get_thread_num (fft.cpp, world.cpp), mas no Android
// compilamos sem OpenMP (os #pragma omp sao ignorados): execucao num so fio. Estes stubs
// resolvem os simbolos em falta no link da .so.
extern "C" {
int omp_get_max_threads(void) { return 1; }
int omp_get_thread_num(void) { return 0; }
}

// A NativeActivity procura ANativeActivity_onCreate na .so via dlsym.
// Como o raylib/native_app_glue vem de uma biblioteca ESTATICA, o linker
// descarta esse simbolo se ninguem o referenciar (a flag -u do CMake do raylib
// nao se propaga para o nosso alvo). Esta referencia forca-o a ficar na .so.
__attribute__((used))
static void (*const kKeepNativeActivityOnCreate)(ANativeActivity*, void*, size_t) =
    &ANativeActivity_onCreate;

static const char* kBase = "/data/data/com.axevdigital.openmicrocosm/files";

// Breadcrumb lido pela MicrocosmActivity na proxima abertura (diagnostico de crash).
static void stage(const char* s) {
    std::ofstream f(std::string(kBase) + "/stage.txt", std::ios::trunc);
    if (f.is_open()) f << s;
    LOGI("stage: %s", s);
}

// Ler dataDir do ficheiro de config escrito pela MicrocosmActivity.
static std::string resolveDataDir() {
    const std::string base = kBase;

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

// Placa mais leve que a do desktop (grilla 128x128 = 1024 x 1024 um).
static WorldConfig mobileConfig() {
    WorldConfig c;
    c.gridX = 128;
    c.gridY = 128;
    c.bacteria = 4000;
    c.detritus = 40;
    c.seed = 1;
    return c;
}

// Contorno + relleno de una celula (la membrana es el poligono `poly`).
// El relleno se dibuja con los dos sentidos de giro: raylib descarta triangulos con el
// sentido contrario (backface culling) y no sabemos el de cada anillo.
static void drawBody(const RingBody& b, Color fill, Color line, float thick) {
    const std::size_t n = b.poly.size();
    if (n < 3) return;
    static std::vector<Vector2> fwd, rev;
    fwd.resize(n + 2);
    rev.resize(n + 2);
    const Vector2 c = {b.centroid.x, b.centroid.y};
    fwd[0] = c;
    rev[0] = c;
    for (std::size_t i = 0; i < n; ++i) {
        const Vector2 p = {b.poly[i].x, b.poly[i].y};
        fwd[i + 1] = p;
        rev[n - i] = p;
    }
    fwd[n + 1] = fwd[1];
    rev[n + 1] = rev[1];
    DrawTriangleFan(fwd.data(), static_cast<int>(n + 2), fill);
    DrawTriangleFan(rev.data(), static_cast<int>(n + 2), fill);
    for (std::size_t i = 0; i < n; ++i)
        DrawLineEx(fwd[i + 1], fwd[(i + 1) % n + 1], thick, line);
}

// ── main: chamado pelo raylib/android_native_app_glue numa thread nativa ──────
int main(int /*argc*/, char** /*argv*/)
{
    stage("native:main");
    LOGI("main() iniciado");

    std::string data_dir = resolveDataDir();
    LOGI("dataDir = %s", data_dir.c_str());

#if defined(BIO_ANDROID)
    try {
        bio::paths::set_data_root(data_dir + "/assets");
        LOGI("asset root = %s/assets", data_dir.c_str());
    } catch (const std::exception& e) {
        LOGE("set_data_root excepcao: %s", e.what());
        stage("native:set_data_root_EXCEPTION");
        return 1;
    }
#endif
    stage("native:paths_ok");

    InitWindow(0, 0, "Open Microcosm");
    LOGI("InitWindow concluido (%d x %d)", GetScreenWidth(), GetScreenHeight());
    stage("native:initwindow_ok");
    SetTargetFPS(60);

    std::unique_ptr<World> world;
    Run run;
    std::string error;
    bool created = false;
    int frame = 0;
    bool first_sim_frame = true;

    Camera2D cam{};
    cam.zoom = 1.0f;
    float prevPinch = 0.0f;
    float stepMs = 0.0f;

    while (!WindowShouldClose()) {
        const int w    = GetScreenWidth();
        const int h    = GetScreenHeight();
        const int unit = std::max(14, h > 0 ? h / 28 : 20);

        // ── Criar a placa (depois de 2 frames, para o ecra de loading aparecer) ──
        if (!created && error.empty() && frame >= 2) {
            stage("native:world_creating");
            try {
                const double t0 = GetTime();
                world = std::make_unique<World>(mobileConfig());
                RunConfig rc;
                rc.spawnFounder = false;
                rc.wildlife = 0.6f;
                rc.competitors = 0;
                run.start(*world, rc, 1);
                created = true;
                LOGI("World criado em %.2f s, %zu celulas", GetTime() - t0, world->cellCount());

                const float radius = 0.5f * std::min(world->width(), world->height()) - world->config().dishMargin;
                cam.target = {0.5f * world->width(), 0.5f * world->height()};
                cam.zoom = 0.5f * static_cast<float>(std::min(w, h)) / (radius + 20.0f);
            } catch (const std::exception& e) {
                error = e.what();
                LOGE("falha a criar World: %s", e.what());
                stage("native:world_EXCEPTION");
            } catch (...) {
                error = "excepcao desconhecida";
                stage("native:world_EXCEPTION");
            }
        }

        // ── Simulacao: 1 passo por frame ──────────────────────────────────────────
        if (created && error.empty()) {
            try {
                const double t0 = GetTime();
                world->step(1.0f / 60.0f);
                run.update(*world, 1.0f / 60.0f);
                stepMs = 0.9f * stepMs + 0.1f * static_cast<float>((GetTime() - t0) * 1000.0);
                if (first_sim_frame) {
                    first_sim_frame = false;
                    stage("native:running");
                }
            } catch (const std::exception& e) {
                error = std::string("step: ") + e.what();
                LOGE("%s", error.c_str());
                stage("native:step_EXCEPTION");
            }
        }

        // ── Toque: arrastar (1 dedo) e pinch (2 dedos) ───────────────────────────
        if (created) {
            const int tc = GetTouchPointCount();
            if (tc == 2) {
                const Vector2 a = GetTouchPosition(0), b = GetTouchPosition(1);
                const float d = std::hypot(a.x - b.x, a.y - b.y);
                if (prevPinch > 1.0f && d > 1.0f)
                    cam.zoom = std::clamp(cam.zoom * (d / prevPinch), 0.05f, 30.0f);
                prevPinch = d;
            } else {
                prevPinch = 0.0f;
                if (tc == 1 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    const Vector2 d = GetMouseDelta();
                    cam.target.x -= d.x / cam.zoom;
                    cam.target.y -= d.y / cam.zoom;
                }
            }
        }
        cam.offset = {0.5f * static_cast<float>(w), 0.5f * static_cast<float>(h)};

        // ── Desenho ──────────────────────────────────────────────────────────────
        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        if (created && error.empty()) {
            BeginMode2D(cam);

            const Vector2 center = {0.5f * world->width(), 0.5f * world->height()};
            const float radius = 0.5f * std::min(world->width(), world->height()) - world->config().dishMargin;
            DrawCircleV(center, radius, {22, 38, 52, 255});
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), radius, {90, 190, 205, 255});

            const float thick = std::max(1.0f, 1.5f / cam.zoom);
            entt::registry& reg = world->registry();
            for (auto [e, body] : reg.view<RingBody>().each()) {
                std::uint8_t r = 180, g = 185, bl = 160;
                if (const CellLook* look = reg.try_get<CellLook>(e)) {
                    r = look->r;
                    g = look->g;
                    bl = look->b;
                }
                drawBody(body, {r, g, bl, 110}, {r, g, bl, 255}, thick);
            }

            EndMode2D();

            char line[256];
            std::snprintf(line, sizeof line, "Celulas: %zu  |  t = %.1f s  |  passo %.1f ms  |  %d FPS",
                          world->cellCount(), world->simTime(), stepMs, GetFPS());
            DrawText(line, unit, unit, unit, {235, 245, 248, 255});
        } else if (!error.empty()) {
            DrawText("Erro no motor", unit, unit, unit * 2, {235, 120, 120, 255});
            DrawText(error.c_str(), unit, unit * 4, unit, {235, 245, 248, 255});
        } else {
            DrawText("Open Microcosm", unit, unit, unit * 2, {235, 245, 248, 255});
            DrawText("A criar a placa...", unit, unit * 4, unit, {90, 190, 205, 255});
        }

        EndDrawing();
        ++frame;
    }

    CloseWindow();
    stage("native:exit_ok");
    return 0;
}
