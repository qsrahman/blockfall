#include "game_types.h"

#include <raylib.h>

int main() {
    constexpr int screenWidth = 960;
    constexpr int screenHeight = 720;

    InitWindow(screenWidth, screenHeight, "Blockfall");
    SetWindowMinSize(800, 600);
    SetTargetFPS(60);

    // Phase 0.2 smoke window: open, render a frame, then close cleanly.
    // Real game loop/input/rendering come in later slices.
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(Color{11, 16, 32, 255});
        DrawText("Blockfall - Phase 0.2 window smoke", 40, 40, 20, Color{237, 243, 255, 255});
        EndDrawing();
        break;
    }

    CloseWindow();
    return 0;
}
