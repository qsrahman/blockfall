#include "input.h"

#include <raylib.h>

namespace blockfall {
namespace {

bool anyDown(int first, int second) {
    return IsKeyDown(first) || IsKeyDown(second);
}

}  // namespace

InputFrame InputMapper::poll() {
    InputFrame frame{};

    const bool left = anyDown(KEY_LEFT, KEY_A);
    frame.moveLeftPressed = left && !leftDown_;
    frame.moveLeftHeld = left;
    leftDown_ = left;

    const bool right = anyDown(KEY_RIGHT, KEY_D);
    frame.moveRightPressed = right && !rightDown_;
    frame.moveRightHeld = right;
    rightDown_ = right;

    frame.softDropHeld = anyDown(KEY_DOWN, KEY_S);

    const bool rotateCw = anyDown(KEY_UP, KEY_X);
    frame.rotateCwPressed = rotateCw && !rotateCwDown_;
    rotateCwDown_ = rotateCw;

    const bool rotateCcw = IsKeyDown(KEY_Z);
    frame.rotateCcwPressed = rotateCcw && !rotateCcwDown_;
    rotateCcwDown_ = rotateCcw;

    const bool hardDrop = IsKeyDown(KEY_SPACE);
    frame.hardDropPressed = hardDrop && !hardDropDown_;
    hardDropDown_ = hardDrop;

    const bool hold = anyDown(KEY_C, KEY_LEFT_SHIFT);
    frame.holdPressed = hold && !holdDown_;
    holdDown_ = hold;

    const bool pause = anyDown(KEY_P, KEY_ESCAPE);
    frame.pausePressed = pause && !pauseDown_;
    pauseDown_ = pause;

    const bool restart = IsKeyDown(KEY_R);
    frame.restartPressed = restart && !restartDown_;
    restartDown_ = restart;

    return frame;
}

void clearPressedEdges(InputFrame& input) {
    input.moveLeftPressed = false;
    input.moveRightPressed = false;
    input.rotateCwPressed = false;
    input.rotateCcwPressed = false;
    input.hardDropPressed = false;
    input.holdPressed = false;
    input.pausePressed = false;
    input.restartPressed = false;
}

}  // namespace blockfall
