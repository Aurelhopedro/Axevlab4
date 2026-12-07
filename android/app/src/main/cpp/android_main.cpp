// android/app/src/main/cpp/android_main.cpp
//
// Motor biosim para Android.
//
// Arquitectura:
//  - Thread de simulacao (simLoop): cria o World, corre os passos, executa comandos vindos da
//    interface e publica um "frame" (floats com os poligonos das celulas) apos cada passo.
//  - Interface principal: WebActivity (WebView + HTML/JS) fala com o motor por JNI
//    (Engine.nativeStart / nativeFrame / nativeCommand ...).
//  - Visualizador de emergencia: main() abaixo (raylib + NativeActivity) mostra o mesmo frame.
//
// Formato do frame (floats):
//   [0]=versao(1) [1]=seq [2]=simTime [3]=celulas [4]=largura [5]=altura [6]=raioPlaca
//   [7]=msPorPasso [8]=pausado [9]=nCorpos, depois por corpo: r,g,b,cx,cy,n, n*(x,y)
//
// Os nomes locais levam prefixo "mc" / "Mc" para nao colidirem com simbolos do biosim.

// NOTA: os headers do biosim vao ANTES do raylib (o raylib define macros como RED/GREEN/PI).
#include "core/paths.hpp"
#include "game/inspect.hpp"
#include "game/run.hpp"
#include "game/sandbox.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <exception>
#include <fstream>
#include <future>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <jni.h>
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

// A NativeActivity (visualizador de emergencia) procura ANativeActivity_onCreate via dlsym.
// A biblioteca do raylib e estatica: esta referencia impede o linker de o descartar.
__attribute__((used))
static void (*const kKeepNativeActivityOnCreate)(ANativeActivity*, void*, size_t) =
    &ANativeActivity_onCreate;

static const char* kMcBase = "/data/data/com.axevdigital.openmicrocosm/files";

// Breadcrumb lido pela MicrocosmActivity na proxima abertura (diagnostico de crash).
static void mcStage(const char* s) {
    std::ofstream f(std::string(kMcBase) + "/stage.txt", std::ios::trunc);
    if (f.is_open()) f << s;
    LOGI("stage: %s", s);
}

// ── Utilitarios JSON / UTF-8 ──────────────────────────────────────────────────
// A JNI (com CheckJNI) aborta com UTF-8 invalido: so deixamos passar sequencias de 1-3 bytes validas.
static std::string mcSanitizeUtf8(const std::string& s) {
    std::string o;
    o.reserve(s.size());
    std::size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            o += static_cast<char>(c);
            ++i;
        } else if (c >= 0xC2 && (c & 0xE0) == 0xC0 && i + 1 < s.size() &&
                   (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80) {
            o.append(s, i, 2);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size() &&
                   (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80 &&
                   (static_cast<unsigned char>(s[i + 2]) & 0xC0) == 0x80) {
            o.append(s, i, 3);
            i += 3;
        } else {
            o += '?';
            ++i;
        }
    }
    return o;
}

static std::string mcStr(const std::string& s) {
    std::string o = "\"";
    for (const char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': break;
        default: o += (c < 0x20) ? ' ' : static_cast<char>(c); break;
        }
    }
    o += '"';
    return o;
}

static std::string mcNum(float v) {
    if (!std::isfinite(v)) v = 0.0f;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.3f", static_cast<double>(v));
    return buf;
}

static const char* mcBool(bool b) { return b ? "true" : "false"; }

static std::string mcErrJson(const std::string& msg) { return "{\"error\":" + mcStr(msg) + "}"; }

// ── Configuracao da placa (mais leve que a do desktop) ────────────────────────
static WorldConfig mcMobileConfig() {
    WorldConfig c;
    c.gridX = 128;
    c.gridY = 128;
    c.bacteria = 2000;
    c.detritus = 40;
    c.seed = 1;
    return c;
}

// ── Estado do motor ───────────────────────────────────────────────────────────
using McClock = std::chrono::steady_clock;

struct McCmd {
    std::string text;
    std::promise<std::string> result;
};

struct McEngine {
    std::mutex m;                                   // frame e erro
    std::shared_ptr<const std::vector<float>> frame;
    std::string error;
    std::atomic<bool> stop{false}, started{false};
    std::atomic<bool> userPaused{false}, sysPaused{false}, resetReq{false};
    std::thread th;
    std::mutex qm;                                  // fila de comandos
    std::deque<std::shared_ptr<McCmd>> queue;
};

static McEngine& mcG() {
    static McEngine* e = new McEngine; // nunca destruido de proposito (evita problemas no fecho)
    return *e;
}

static void mcSetError(const std::string& e) {
    std::lock_guard<std::mutex> lk(mcG().m);
    mcG().error = e;
}

static std::string mcGetError() {
    std::lock_guard<std::mutex> lk(mcG().m);
    return mcG().error;
}

static float mcDishRadius(const World& w) {
    return 0.5f * std::min(w.width(), w.height()) - w.config().dishMargin;
}

// ── Empacotar o frame ─────────────────────────────────────────────────────────
static std::shared_ptr<const std::vector<float>> mcPackFrame(World& world, float stepMs, bool paused,
                                                             std::uint64_t seq) {
    auto out = std::make_shared<std::vector<float>>();
    std::vector<float>& v = *out;
    v.reserve(8192);
    v.push_back(1.0f);
    v.push_back(static_cast<float>(seq));
    v.push_back(world.simTime());
    v.push_back(static_cast<float>(world.cellCount()));
    v.push_back(world.width());
    v.push_back(world.height());
    v.push_back(mcDishRadius(world));
    v.push_back(stepMs);
    v.push_back(paused ? 1.0f : 0.0f);
    v.push_back(0.0f); // nCorpos (preenchido no fim)

    std::size_t count = 0;
    entt::registry& reg = world.registry();
    for (auto [e, body] : reg.view<RingBody>().each()) {
        const std::size_t n = body.poly.size();
        if (n < 3) continue;
        float r = 180.0f, g = 185.0f, b = 160.0f;
        if (const CellLook* look = reg.try_get<CellLook>(e)) {
            r = static_cast<float>(look->r);
            g = static_cast<float>(look->g);
            b = static_cast<float>(look->b);
        }
        v.push_back(r);
        v.push_back(g);
        v.push_back(b);
        v.push_back(body.centroid.x);
        v.push_back(body.centroid.y);
        v.push_back(static_cast<float>(n));
        for (const Vec2& p : body.poly) {
            v.push_back(p.x);
            v.push_back(p.y);
        }
        ++count;
    }
    v[9] = static_cast<float>(count);
    return out;
}

// ── Ficha de inspeccao e meio em JSON ─────────────────────────────────────────
static std::string mcInspectionJson(const Inspection& in) {
    std::string o = "{\"valid\":";
    o += mcBool(in.valid);
    o += ",\"live\":";
    o += mcBool(in.live);
    o += ",\"dead\":";
    o += mcBool(in.dead);
    o += ",\"title\":" + mcStr(in.title);
    o += ",\"subtitle\":" + mcStr(in.subtitle);
    o += ",\"blurb\":" + mcStr(in.blurb);
    o += ",\"headline\":" + mcStr(in.headline);
    o += ",\"at\":[" + mcNum(in.at.x) + "," + mcNum(in.at.y) + "]";
    o += ",\"radius\":" + mcNum(in.radius);
    o += ",\"sections\":[";
    for (std::size_t i = 0; i < in.sections.size(); ++i) {
        if (i) o += ',';
        const InspectSection& s = in.sections[i];
        o += "{\"t\":" + mcStr(s.title) + ",\"l\":[";
        for (std::size_t k = 0; k < s.lines.size(); ++k) {
            if (k) o += ',';
            o += "[" + mcStr(s.lines[k].label) + "," + mcStr(s.lines[k].value) + "]";
        }
        o += "]}";
    }
    o += "]}";
    return o;
}

static std::string mcMediumJson(const World& w) {
    const MediumParams& m = w.medium();
    std::string o = "{";
    o += "\"temperature\":" + mcNum(m.temperature);
    o += ",\"salinity\":" + mcNum(m.salinity);
    o += ",\"light\":" + mcNum(m.surfaceLight);
    o += ",\"nutrients\":" + mcNum(w.meanConcentration(w.nutrients()));
    o += ",\"phosphate\":" + mcNum(w.meanConcentration(w.phosphate()));
    o += ",\"nitrogen\":" + mcNum(w.meanConcentration(w.nitrogen()));
    o += "}";
    return o;
}

static std::string mcCatalogJson() {
    std::string o = "[";
    const int n = beingCount();
    for (int i = 0; i < n; ++i) {
        const Being b = beingAt(i);
        if (i) o += ',';
        o += "{\"i\":" + std::to_string(i) + ",\"n\":" + mcStr(beingName(b)) + ",\"c\":" +
             mcStr(categoryName(categoryOf(b))) + "}";
    }
    o += "]";
    return o;
}

// ── Comandos (correm na thread de simulacao) ──────────────────────────────────
static std::string mcRunCommand(World& w, Picked& sel, const std::string& text) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    McEngine& e = mcG();

    if (op == "catalog") {
        static std::string cached;
        if (cached.empty()) cached = mcCatalogJson();
        return cached;
    }
    if (op == "pick") {
        float x = 0.0f, y = 0.0f, tol = 8.0f;
        in >> x >> y >> tol;
        const Picked p = w.pick(Vec2{x, y}, tol, 0);
        if (!p) {
            sel = Picked{};
            return "{}";
        }
        sel = p;
        const Inspection ins = buildInspection(w, sel);
        return ins.valid ? mcInspectionJson(ins) : "{}";
    }
    if (op == "info") {
        if (!sel) return "{}";
        Vec2 at;
        locatePicked(w, sel, at);
        const Inspection ins = buildInspection(w, sel);
        return ins.valid ? mcInspectionJson(ins) : "{}";
    }
    if (op == "clear") {
        sel = Picked{};
        return "{}";
    }
    if (op == "spawn") {
        int idx = -1;
        float x = 0.0f, y = 0.0f;
        in >> idx >> x >> y;
        if (idx < 0 || idx >= beingCount()) return mcErrJson("ser invalido");
        const float dx = x - 0.5f * w.width(), dy = y - 0.5f * w.height();
        if (std::sqrt(dx * dx + dy * dy) > mcDishRadius(w) - 5.0f) return mcErrJson("fora da placa");
        w.spawnBeing(beingAt(idx), Vec2{x, y}, 0.0f);
        return "{\"ok\":true}";
    }
    if (op == "medium") return mcMediumJson(w);
    if (op == "set") {
        std::string key;
        float v = 0.0f;
        in >> key >> v;
        if (!std::isfinite(v)) return mcErrJson("valor invalido");
        if (key == "temperature") {
            w.medium().temperature = std::clamp(v, 0.0f, 50.0f);
            w.refreshMedium();
        } else if (key == "salinity") {
            w.medium().salinity = std::clamp(v, 0.0f, 100.0f);
            w.refreshMedium();
        } else if (key == "light") {
            w.medium().surfaceLight = std::clamp(v, 0.0f, 3.0f);
        } else if (key == "nutrients") {
            w.setMeanConcentration(w.nutrients(), std::clamp(v, 0.0f, 20000.0f));
        } else if (key == "phosphate") {
            w.setMeanConcentration(w.phosphateField(), std::clamp(v, 0.0f, 5000.0f));
        } else if (key == "nitrogen") {
            w.setMeanConcentration(w.nitrogenField(), std::clamp(v, 0.0f, 20000.0f));
        } else {
            return mcErrJson("parametro desconhecido");
        }
        return mcMediumJson(w);
    }
    if (op == "pause") {
        int p = 0;
        in >> p;
        e.userPaused.store(p != 0);
        return "{\"ok\":true}";
    }
    if (op == "reset") {
        e.resetReq.store(true);
        return "{\"ok\":true}";
    }
    return mcErrJson("comando desconhecido");
}

// ── Thread de simulacao ───────────────────────────────────────────────────────
static void mcSimLoop() {
    McEngine& e = mcG();
    try {
        std::unique_ptr<World> world;
        std::unique_ptr<Run> run;
        Picked sel;

        auto create = [&]() {
            mcStage("native:world_creating");
            const auto t0 = McClock::now();
            world = std::make_unique<World>(mcMobileConfig());
            run = std::make_unique<Run>();
            RunConfig rc;
            rc.spawnFounder = false;
            rc.wildlife = 0.5f;
            rc.competitors = 0;
            run->start(*world, rc, 1);
            sel = Picked{};
            LOGI("World criado em %.2f s, %zu celulas",
                 std::chrono::duration<double>(McClock::now() - t0).count(), world->cellCount());
        };
        create();

        float stepMs = 0.0f;
        bool firstFrame = true;
        bool dirty = true;
        std::uint64_t seq = 0;

        while (!e.stop.load()) {
            const auto s0 = McClock::now();

            // 1) comandos da interface
            for (;;) {
                std::shared_ptr<McCmd> c;
                {
                    std::lock_guard<std::mutex> lk(e.qm);
                    if (e.queue.empty()) break;
                    c = e.queue.front();
                    e.queue.pop_front();
                }
                std::string r;
                try {
                    r = mcRunCommand(*world, sel, c->text);
                } catch (const std::exception& ex) {
                    r = mcErrJson(ex.what());
                }
                c->result.set_value(mcSanitizeUtf8(r));
                dirty = true;
            }
            if (e.resetReq.exchange(false)) {
                create();
                dirty = true;
            }

            // 2) passo de simulacao
            const bool paused = e.userPaused.load() || e.sysPaused.load();
            if (!paused) {
                world->step(1.0f / 60.0f);
                run->update(*world, 1.0f / 60.0f);
                const float ms = static_cast<float>(
                    std::chrono::duration<double, std::milli>(McClock::now() - s0).count());
                stepMs = 0.9f * stepMs + 0.1f * ms;
                dirty = true;
            }

            // 3) publicar o frame
            if (dirty) {
                ++seq;
                auto f = mcPackFrame(*world, stepMs, paused, seq);
                {
                    std::lock_guard<std::mutex> lk(e.m);
                    e.frame = std::move(f);
                }
                dirty = false;
                if (firstFrame) {
                    firstFrame = false;
                    mcStage("native:running");
                }
            }

            // 4) nao correr mais depressa que o tempo real (poupa bateria)
            const auto elapsed = McClock::now() - s0;
            const auto budget = std::chrono::microseconds(paused ? 30000 : 16667);
            if (elapsed < budget) std::this_thread::sleep_for(budget - elapsed);
        }
    } catch (const std::exception& ex) {
        LOGE("mcSimLoop excepcao: %s", ex.what());
        mcStage("native:sim_EXCEPTION");
        mcSetError(ex.what());
    } catch (...) {
        mcStage("native:sim_EXCEPTION");
        mcSetError("excepcao desconhecida");
    }
}

static void mcEngineStart(const std::string& dataDir) {
    McEngine& e = mcG();
    if (e.started.exchange(true)) return;
    e.stop.store(false);
    {
        std::lock_guard<std::mutex> lk(e.m);
        e.error.clear();
        e.frame.reset();
    }
#if defined(BIO_ANDROID)
    try {
        bio::paths::set_data_root(dataDir + "/assets");
        LOGI("asset root = %s/assets", dataDir.c_str());
    } catch (const std::exception& ex) {
        LOGE("set_data_root excepcao: %s", ex.what());
        mcStage("native:set_data_root_EXCEPTION");
        mcSetError(ex.what());
        e.started.store(false);
        return;
    }
#else
    (void)dataDir;
#endif
    e.th = std::thread(mcSimLoop);
}

static void mcEngineStop() {
    McEngine& e = mcG();
    if (!e.started.load()) return;
    e.stop.store(true);
    if (e.th.joinable()) e.th.join();
    {
        std::lock_guard<std::mutex> lk(e.qm);
        for (auto& c : e.queue) c->result.set_value("{}");
        e.queue.clear();
    }
    e.started.store(false);
    mcStage("native:exit_ok");
}

static std::string mcEngineCommand(const std::string& text) {
    McEngine& e = mcG();
    if (!e.started.load()) return mcErrJson("motor parado");
    const std::string err = mcGetError();
    if (!err.empty()) return mcErrJson(err);
    auto c = std::make_shared<McCmd>();
    c->text = text;
    std::future<std::string> fut = c->result.get_future();
    {
        std::lock_guard<std::mutex> lk(e.qm);
        e.queue.push_back(c);
    }
    if (fut.wait_for(std::chrono::seconds(4)) != std::future_status::ready) return mcErrJson("tempo esgotado");
    return fut.get();
}

// ── JNI (classe com.axevdigital.openmicrocosm.Engine) ─────────────────────────
extern "C" {

JNIEXPORT void JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeStart(JNIEnv* env, jclass, jstring dir) {
    const char* d = env->GetStringUTFChars(dir, nullptr);
    const std::string s = d ? d : "";
    if (d) env->ReleaseStringUTFChars(dir, d);
    mcEngineStart(s);
}

JNIEXPORT void JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeStop(JNIEnv*, jclass) { mcEngineStop(); }

JNIEXPORT void JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeSetPaused(JNIEnv*, jclass, jboolean p) {
    mcG().sysPaused.store(p != JNI_FALSE);
}

JNIEXPORT jfloatArray JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeFrame(JNIEnv* env, jclass) {
    std::shared_ptr<const std::vector<float>> f;
    {
        std::lock_guard<std::mutex> lk(mcG().m);
        f = mcG().frame;
    }
    if (!f || f->empty()) return nullptr;
    jfloatArray arr = env->NewFloatArray(static_cast<jsize>(f->size()));
    if (!arr) return nullptr;
    env->SetFloatArrayRegion(arr, 0, static_cast<jsize>(f->size()), f->data());
    return arr;
}

JNIEXPORT jstring JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeError(JNIEnv* env, jclass) {
    return env->NewStringUTF(mcSanitizeUtf8(mcGetError()).c_str());
}

JNIEXPORT jstring JNICALL Java_com_axevdigital_openmicrocosm_Engine_nativeCommand(JNIEnv* env, jclass, jstring cmd) {
    const char* c = env->GetStringUTFChars(cmd, nullptr);
    const std::string text = c ? c : "";
    if (c) env->ReleaseStringUTFChars(cmd, c);
    return env->NewStringUTF(mcSanitizeUtf8(mcEngineCommand(text)).c_str());
}

} // extern "C"

// ── Visualizador de emergencia (raylib + NativeActivity) ──────────────────────
static std::string mcResolveDataDir() {
    const std::string base = kMcBase;
    std::ifstream f(base + "/microcosm_data_dir.txt");
    if (f.is_open()) {
        std::string dir;
        std::getline(f, dir);
        if (!dir.empty()) return dir;
    }
    return base;
}

int main(int /*argc*/, char** /*argv*/)
{
    mcStage("native:main");
    mcEngineStart(mcResolveDataDir());

    InitWindow(0, 0, "Open Microcosm");
    SetTargetFPS(60);

    Camera2D cam{};
    cam.zoom = 1.0f;
    bool camInit = false;
    float prevPinch = 0.0f;

    while (!WindowShouldClose()) {
        const int w = GetScreenWidth();
        const int h = GetScreenHeight();
        const int unit = std::max(14, h > 0 ? h / 28 : 20);

        std::shared_ptr<const std::vector<float>> fr;
        std::string err;
        {
            std::lock_guard<std::mutex> lk(mcG().m);
            fr = mcG().frame;
            err = mcG().error;
        }

        if (fr && fr->size() >= 10 && !camInit) {
            camInit = true;
            cam.target = {0.5f * (*fr)[4], 0.5f * (*fr)[5]};
            cam.zoom = 0.5f * static_cast<float>(std::min(w, h)) / ((*fr)[6] + 20.0f);
        }

        const int tc = GetTouchPointCount();
        if (tc == 2) {
            const Vector2 a = GetTouchPosition(0), b = GetTouchPosition(1);
            const float d = std::hypot(a.x - b.x, a.y - b.y);
            if (prevPinch > 1.0f && d > 1.0f) cam.zoom = std::clamp(cam.zoom * (d / prevPinch), 0.05f, 30.0f);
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

        BeginDrawing();
        ClearBackground({13, 19, 30, 255});
        if (!err.empty()) {
            DrawText("Erro no motor", unit, unit, unit * 2, {235, 120, 120, 255});
            DrawText(err.c_str(), unit, unit * 4, unit, {235, 245, 248, 255});
        } else if (fr && fr->size() >= 10) {
            const std::vector<float>& d = *fr;
            BeginMode2D(cam);
            const Vector2 center = {0.5f * d[4], 0.5f * d[5]};
            DrawCircleV(center, d[6], {22, 38, 52, 255});
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), d[6], {90, 190, 205, 255});
            const float thick = std::max(1.0f, 1.5f / cam.zoom);
            std::size_t p = 10;
            const int nb = static_cast<int>(d[9]);
            for (int k = 0; k < nb && p + 6 <= d.size(); ++k) {
                const auto n = static_cast<std::size_t>(d[p + 5]);
                if (p + 6 + 2 * n > d.size()) break;
                const Color col = {static_cast<unsigned char>(d[p]), static_cast<unsigned char>(d[p + 1]),
                                   static_cast<unsigned char>(d[p + 2]), 255};
                for (std::size_t i = 0; i < n; ++i) {
                    const Vector2 a = {d[p + 6 + 2 * i], d[p + 7 + 2 * i]};
                    const std::size_t j = (i + 1) % n;
                    const Vector2 b = {d[p + 6 + 2 * j], d[p + 7 + 2 * j]};
                    DrawLineEx(a, b, thick, col);
                }
                p += 6 + 2 * n;
            }
            EndMode2D();
            char line[200];
            std::snprintf(line, sizeof line, "Celulas: %d  |  t = %.1f s  |  %d FPS", static_cast<int>(d[3]),
                          static_cast<double>(d[2]), GetFPS());
            DrawText(line, unit, unit, unit, {235, 245, 248, 255});
        } else {
            DrawText("Open Microcosm", unit, unit, unit * 2, {235, 245, 248, 255});
            DrawText("A criar a placa...", unit, unit * 4, unit, {90, 190, 205, 255});
        }
        EndDrawing();
    }

    mcEngineStop();
    CloseWindow();
    return 0;
}
