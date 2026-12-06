// android/app/src/main/cpp/android_main.cpp
//
// Ponto de entrada nativo para raylib PLATFORM_ANDROID.
// O raylib (PLATFORM_ANDROID) redefine main() como android_main e gere
// a NativeActivity + surface internamente via android_native_app_glue.
//
// Arquitectura:
//  - Thread de simulacao: cria o World, corre os passos e publica um "snapshot" (poligonos das
//    celulas) apos cada passo.
//  - Thread principal (raylib): so desenha o ultimo snapshot e trata o toque, por isso o ecra
//    responde mesmo que a simulacao seja lenta (evita o ANR do Android).
// Toque: 1 dedo arrasta a vista, 2 dedos fazem zoom (pinch).

// NOTA: os headers do biosim vao ANTES do raylib (o raylib define macros como RED/GREEN/PI).
#include "core/paths.hpp"
#include "game/run.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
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
    c.bacteria = 2000;
    c.detritus = 40;
    c.seed = 1;
    return c;
}

// ── Snapshot: o que a thread de desenho precisa (sem tocar no World) ──────────
struct BodySnap {
    std::vector<Vector2> pts; // poligono da membrana
    Vector2 c{};              // centroide
    Color col{180, 185, 160, 255};
};

struct Snapshot {
    std::vector<BodySnap> bodies;
    std::size_t cells = 0;
    float simTime = 0.0f;
    float stepMs = 0.0f;
    float width = 0.0f, height = 0.0f, dishRadius = 0.0f;
};

struct Shared {
    std::mutex m;
    std::shared_ptr<const Snapshot> snap;
    std::string error;
    std::atomic<bool> stop{false};
};

static void publish(Shared& sh, std::shared_ptr<const Snapshot> s) {
    std::lock_guard<std::mutex> lk(sh.m);
    sh.snap = std::move(s);
}

static void setError(Shared& sh, const std::string& e) {
    std::lock_guard<std::mutex> lk(sh.m);
    sh.error = e;
}

// ── Thread de simulacao ─────────────────────────────────────────────────────
static void simThread(Shared* shp) {
    Shared& sh = *shp;
    using clock = std::chrono::steady_clock;
    try {
        stage("native:world_creating");
        const auto t0 = clock::now();
        auto world = std::make_unique<World>(mobileConfig());
        Run run;
        RunConfig rc;
        rc.spawnFounder = false;
        rc.wildlife = 0.5f;
        rc.competitors = 0;
        run.start(*world, rc, 1);
        LOGI("World criado em %.2f s, %zu celulas",
             std::chrono::duration<double>(clock::now() - t0).count(), world->cellCount());

        const float dishRadius =
            0.5f * std::min(world->width(), world->height()) - world->config().dishMargin;
        float stepMs = 0.0f;
        bool first = true;

        while (!sh.stop.load()) {
            const auto s0 = clock::now();
            world->step(1.0f / 60.0f);
            run.update(*world, 1.0f / 60.0f);
            const float ms = static_cast<float>(
                std::chrono::duration<double, std::milli>(clock::now() - s0).count());
            stepMs = 0.9f * stepMs + 0.1f * ms;

            auto snap = std::make_shared<Snapshot>();
            snap->cells = world->cellCount();
            snap->simTime = world->simTime();
            snap->stepMs = stepMs;
            snap->width = world->width();
            snap->height = world->height();
            snap->dishRadius = dishRadius;
            entt::registry& reg = world->registry();
            for (auto [e, body] : reg.view<RingBody>().each()) {
                if (body.poly.size() < 3) continue;
                BodySnap b;
                b.c = {body.centroid.x, body.centroid.y};
                b.pts.reserve(body.poly.size());
                for (const Vec2& p : body.poly) b.pts.push_back({p.x, p.y});
                if (const CellLook* look = reg.try_get<CellLook>(e))
                    b.col = {look->r, look->g, look->b, 255};
                snap->bodies.push_back(std::move(b));
            }
            publish(sh, std::move(snap));

            if (first) {
                first = false;
                stage("native:running");
            }

            // Nao correr mais depressa que o tempo real (poupa bateria).
            const auto elapsed = clock::now() - s0;
            const auto budget = std::chrono::microseconds(16667);
            if (elapsed < budget) std::this_thread::sleep_for(budget - elapsed);
        }
    } catch (const std::exception& e) {
        LOGE("simThread excepcao: %s", e.what());
        stage("native:sim_EXCEPTION");
        setError(sh, e.what());
    } catch (...) {
        stage("native:sim_EXCEPTION");
        setError(sh, "excepcao desconhecida");
    }
}

// Contorno + relleno de una celula. El relleno se dibuja con los dos sentidos de giro: raylib
// descarta triangulos con el sentido contrario (backface culling).
static void drawBody(const BodySnap& b, float thick) {
    const std::size_t n = b.pts.size();
    static std::vector<Vector2> fwd, rev;
    fwd.resize(n + 2);
    rev.resize(n + 2);
    fwd[0] = b.c;
    rev[0] = b.c;
    for (std::size_t i = 0; i < n; ++i) {
        fwd[i + 1] = b.pts[i];
        rev[n - i] = b.pts[i];
    }
    fwd[n + 1] = fwd[1];
    rev[n + 1] = rev[1];
    const Color fill = {b.col.r, b.col.g, b.col.b, 70};
    DrawTriangleFan(fwd.data(), static_cast<int>(n + 2), fill);
    DrawTriangleFan(rev.data(), static_cast<int>(n + 2), fill);
    for (std::size_t i = 0; i < n; ++i)
        DrawLineEx(fwd[i + 1], fwd[(i + 1) % n + 1], thick, b.col);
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

    Shared shared;
    std::thread sim(simThread, &shared);

    Camera2D cam{};
    cam.zoom = 1.0f;
    bool camInit = false;
    float prevPinch = 0.0f;

    while (!WindowShouldClose()) {
        const int w    = GetScreenWidth();
        const int h    = GetScreenHeight();
        const int unit = std::max(14, h > 0 ? h / 28 : 20);

        std::shared_ptr<const Snapshot> snap;
        std::string error;
        {
            std::lock_guard<std::mutex> lk(shared.m);
            snap = shared.snap;
            error = shared.error;
        }

        if (snap && !camInit) {
            camInit = true;
            cam.target = {0.5f * snap->width, 0.5f * snap->height};
            cam.zoom = 0.5f * static_cast<float>(std::min(w, h)) / (snap->dishRadius + 20.0f);
        }

        // ── Toque: arrastar (1 dedo) e pinch (2 dedos) ───────────────────────────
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
        cam.offset = {0.5f * static_cast<float>(w), 0.5f * static_cast<float>(h)};

        // ── Desenho ──────────────────────────────────────────────────────────────
        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        if (!error.empty()) {
            DrawText("Erro no motor", unit, unit, unit * 2, {235, 120, 120, 255});
            DrawText(error.c_str(), unit, unit * 4, unit, {235, 245, 248, 255});
        } else if (snap) {
            BeginMode2D(cam);
            const Vector2 center = {0.5f * snap->width, 0.5f * snap->height};
            DrawCircleV(center, snap->dishRadius, {22, 38, 52, 255});
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), snap->dishRadius,
                            {90, 190, 205, 255});
            const float thick = std::max(1.0f, 1.5f / cam.zoom);
            for (const BodySnap& b : snap->bodies) drawBody(b, thick);
            EndMode2D();

            char line[256];
            std::snprintf(line, sizeof line, "Celulas: %zu  |  t = %.1f s  |  passo %.0f ms  |  %d FPS",
                          snap->cells, snap->simTime, snap->stepMs, GetFPS());
            DrawText(line, unit, unit, unit, {235, 245, 248, 255});
        } else {
            DrawText("Open Microcosm", unit, unit, unit * 2, {235, 245, 248, 255});
            DrawText("A criar a placa...", unit, unit * 4, unit, {90, 190, 205, 255});
        }

        EndDrawing();
    }

    shared.stop.store(true);
    if (sim.joinable()) sim.join();
    CloseWindow();
    stage("native:exit_ok");
    return 0;
}
