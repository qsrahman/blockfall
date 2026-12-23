#include "input.h"

#include <raylib.h>

#include <algorithm>

namespace blockfall {

RawInput pollRawInput() {
    RawInput raw{};
    raw.arrowLeft = IsKeyDown(KEY_LEFT);
    raw.arrowRight = IsKeyDown(KEY_RIGHT);
    raw.arrowUp = IsKeyDown(KEY_UP);
    raw.arrowDown = IsKeyDown(KEY_DOWN);

    raw.keyA = IsKeyDown(KEY_A);
    raw.keyC = IsKeyDown(KEY_C);
    raw.keyD = IsKeyDown(KEY_D);
    raw.keyF11 = IsKeyDown(KEY_F11);
    raw.keyM = IsKeyDown(KEY_M);
    raw.keyN = IsKeyDown(KEY_N);
    raw.keyP = IsKeyDown(KEY_P);
    raw.keyQ = IsKeyDown(KEY_Q);
    raw.keyR = IsKeyDown(KEY_R);
    raw.keyS = IsKeyDown(KEY_S);
    raw.keyW = IsKeyDown(KEY_W);
    raw.keyX = IsKeyDown(KEY_X);
    raw.keyZ = IsKeyDown(KEY_Z);
    raw.keyEnter = IsKeyDown(KEY_ENTER);
    raw.keyEscape = IsKeyDown(KEY_ESCAPE);
    raw.keySpace = IsKeyDown(KEY_SPACE);
    raw.keyLeftShift = IsKeyDown(KEY_LEFT_SHIFT);
    raw.keyLeftAlt = IsKeyDown(KEY_LEFT_ALT);
    raw.keyRightAlt = IsKeyDown(KEY_RIGHT_ALT);

    raw.mouseClicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    raw.windowFocused = IsWindowFocused();

    const Vector2 mouse = GetMousePosition();
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const float scale = std::min(static_cast<float>(screenWidth) / 960.0f,
                                 static_cast<float>(screenHeight) / 720.0f);
    const float viewportWidth = 960.0f * scale;
    const float viewportHeight = 720.0f * scale;
    const float offsetX = (static_cast<float>(screenWidth) - viewportWidth) * 0.5f;
    const float offsetY = (static_cast<float>(screenHeight) - viewportHeight) * 0.5f;
    raw.mouseX = static_cast<int>((mouse.x - offsetX) / scale);
    raw.mouseY = static_cast<int>((mouse.y - offsetY) / scale);
    return raw;
}

}  // namespace blockfall
