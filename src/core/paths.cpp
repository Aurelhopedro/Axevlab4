#include "core/paths.hpp"

#include <cstdlib>
#include <filesystem>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

// ── Android: dataDir definido em runtime pela MicrocosmActivity ──────────────
#if defined(BIO_ANDROID)
static std::string g_android_asset_root;   // preenchido por bio::paths::set_data_root()

namespace bio::paths {
void set_data_root(const std::string& path) {
    g_android_asset_root = path;
}
}
#endif

// ── executableDir ─────────────────────────────────────────────────────────────
std::string executableDir() {
#if defined(BIO_ANDROID)
    return "";   // não aplicável em Android; usamos g_android_asset_root
#endif
    std::error_code ec;
#if defined(_WIN32)
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (n == 0 || n == MAX_PATH)
        return "";
    return fs::path(buf).parent_path().string();
#elif defined(__APPLE__)
    char buf[4096];
    uint32_t size = sizeof buf;
    if (_NSGetExecutablePath(buf, &size) != 0)
        return "";
    return fs::canonical(buf, ec).parent_path().string();
#else
    const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    return ec ? std::string() : exe.parent_path().string();
#endif
}

// ── assetPath ─────────────────────────────────────────────────────────────────
std::string assetPath(const std::string& relative) {
#if defined(BIO_ANDROID)
    // Em Android: assets descarregados ficam em g_android_asset_root/
    // (preenchido por bio::paths::set_data_root antes de InitWindow)
    if (!g_android_asset_root.empty())
        return (fs::path(g_android_asset_root) / relative).string();
    // Fallback de segurança — nunca devia chegar aqui
    return relative;
#endif

    static const fs::path base = [] {
        std::error_code ec;
        const std::string dir = executableDir();
        if (!dir.empty() && fs::is_directory(fs::path(dir) / "assets", ec))
            return fs::path(dir) / "assets";
#ifdef BIO_ASSET_DIR
        return fs::path(BIO_ASSET_DIR);
#else
        return fs::path("assets");
#endif
    }();
    return (base / relative).string();
}

// ── userDataDir ───────────────────────────────────────────────────────────────
std::string userDataDir() {
#if defined(BIO_ANDROID)
    // Em Android, userDataDir == dataDir do processo (getFilesDir())
    // que é o pai de g_android_asset_root (…/files/assets → …/files)
    if (!g_android_asset_root.empty()) {
        fs::path p(g_android_asset_root);
        return p.parent_path().string();
    }
    return "/data/data/com.axevdigital.openmicrocosm/files";
#endif

    fs::path base;
#if defined(_WIN32)
    if (const char* appdata = std::getenv("APPDATA"); appdata && *appdata)
        base = appdata;
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME"); home && *home)
        base = fs::path(home) / "Library" / "Application Support";
#else
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg)
        base = xdg;
    else if (const char* home = std::getenv("HOME"); home && *home)
        base = fs::path(home) / ".local" / "share";
#endif
    if (base.empty())
        base = ".";
    // El proyecto se llamaba BioGame: la carpeta vieja se renombra la primera vez (placas, escenas,
    // paquetes y opciones siguen ahí).
    const fs::path dir = base / "openmicrocosm";
    std::error_code ec;
    if (const fs::path old = base / "biogame"; !fs::exists(dir, ec) && fs::is_directory(old, ec))
        fs::rename(old, dir, ec);
    return dir.string();
}

// ── userDataSubdir ────────────────────────────────────────────────────────────
std::string userDataSubdir(const char* name, const char* legacyName) {
    const fs::path dir = fs::path(userDataDir()) / name;
    if (legacyName) {
        std::error_code ec;
        const fs::path old = fs::path(userDataDir()) / legacyName;
        if (!fs::exists(dir, ec) && fs::is_directory(old, ec))
            fs::rename(old, dir, ec);
    }
    return dir.string();
}
