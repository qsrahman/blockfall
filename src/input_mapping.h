#pragma once

#include "app_controller.h"
#include "game_types.h"

namespace blockfall {

// Held keyboard/mouse/window state sampled from the platform layer. The pure
// InputMapper turns it into fresh UI/gameplay edges and timed menu repeats.
struct RawInput {
    bool arrowLeft = false;
    bool arrowRight = false;
    bool arrowUp = false;
    bool arrowDown = false;

    bool keyA = false;
    bool keyC = false;
    bool keyD = false;
    bool keyF11 = false;
    bool keyM = false;
    bool keyN = false;
    bool keyP = false;
    bool keyQ = false;
    bool keyR = false;
    bool keyS = false;
    bool keyW = false;
    bool keyX = false;
    bool keyZ = false;
    bool keyEnter = false;
    bool keyEscape = false;
    bool keySpace = false;
    bool keyLeftShift = false;
    bool keyLeftAlt = false;
    bool keyRightAlt = false;

    bool mouseClicked = false;
    int mouseX = 0;
    int mouseY = 0;
    bool windowFocused = true;
};

struct MappedInput {
    InputFrame gameplay;
    UiInput ui;
};

inline constexpr double kMenuRepeatDelaySeconds = 0.35;
inline constexpr double kMenuRepeatIntervalSeconds = 0.09;

struct RepeatState {
    bool held = false;
    double elapsed = 0.0;
    double threshold = 0.0;
};

class InputMapper {
public:
    MappedInput poll(const RawInput& raw, double frameDeltaSeconds);

    // Called after a UI state transition so keys already held cannot leak a
    // fresh press or repeat from the previous screen into the new one.
    void rebaseUiNavigation(const RawInput& raw);

private:
    bool leftDown_ = false;
    bool rightDown_ = false;
    bool upNavDown_ = false;
    bool downNavDown_ = false;
    bool rotateCwDown_ = false;
    bool rotateCcwDown_ = false;
    bool hardDropDown_ = false;
    bool holdDown_ = false;
    bool pauseDown_ = false;

    bool enterDown_ = false;
    bool escapeDown_ = false;
    bool quitDown_ = false;
    bool soundDown_ = false;
    bool musicDown_ = false;
    bool restartDown_ = false;
    bool fullscreenDown_ = false;

    RepeatState repeatUp_{};
    RepeatState repeatDown_{};
};

}  // namespace blockfall
