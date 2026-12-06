// android/app/src/main/cpp/android_main.cpp
//
// Etapa 1 do porte para Android: NativeActivity + raylib (PLATFORM_ANDROID).
//
// O raylib 5.5 já traz o native_app_glue e define android_main(), que chama este main().
// Aqui só se prova que a janela, o OpenGL ES e o toque funcionam, antes de ligar o App real
// (mundo, renderer e interface), que vem nas etapas seguintes.

#include <raylib.h>

#include <algorithm>
#include <cstdio>

int main(int /*argc*/, char** /*argv*/) {
    InitWindow(0, 0, "Open Microcosm"); // 0 x 0: usa a tela inteira
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        const int w = GetScreenWidth();
        const int h = GetScreenHeight();
        const int unit = std::max(14, h / 22); // tamanho de texto proporcional a tela

        BeginDrawing();
        ClearBackground({13, 19, 30, 255});

        DrawText("Open Microcosm", unit, unit, unit * 2, {235, 245, 248, 255});
        DrawText("Etapa 1: raylib + OpenGL ES no Android", unit, unit * 4, unit, {90, 190, 205, 255});

        char line[128];
        std::snprintf(line, sizeof line, "Tela %d x %d   %d FPS   toques: %d", w, h, GetFPS(), GetTouchPointCount());
        DrawText(line, unit, unit * 6, unit, {200, 205, 210, 255});
        DrawText("Toque na tela para desenhar", unit, unit * 8, unit, {150, 160, 170, 255});

        // Uma bolinha por dedo (ate 10 pontos de toque).
        for (int i = 0; i < GetTouchPointCount(); ++i) {
            const Vector2 p = GetTouchPosition(i);
            DrawCircleV(p, static_cast<float>(unit) * 2.0f, {90, 190, 205, 180});
            DrawCircleLinesV(p, static_cast<float>(unit) * 2.0f, {235, 245, 248, 255});
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}
