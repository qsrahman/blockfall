#include "input_mapping.h"

#include <algorithm>

namespace blockfall {
namespace {

bool menuUpHeld(const RawInput& raw) { return raw.arrowUp || raw.keyW; }
bool menuDownHeld(const RawInput& raw) { return raw.arrowDown || raw.keyS; }
bool menuLeftHeld(const RawInput& raw) { return raw.arrowLeft || raw.keyA; }
bool menuRightHeld(const RawInput& raw) { return raw.arrowRight || raw.keyD; }

bool repeatDue(RepeatState& state, bool held, double deltaSeconds) {
    if (!held) {
        state = {};
        return false;
    }
    if (!state.held) {
        state.held = true;
        state.elapsed = 0.0;
        state.threshold = kMenuRepeatDelaySeconds;
        return false;
    }
    state.elapsed += std::max(0.0, deltaSeconds);
    if (state.elapsed >= state.threshold) {
        state.threshold = state.elapsed + kMenuRepeatIntervalSeconds;
        return true;
    }
    return false;
}

}  // namespace

void InputMapper::rebaseUiNavigation(const RawInput& raw) {
    const bool upHeld = menuUpHeld(raw);
    const bool downHeld = menuDownHeld(raw);
    upNavDown_ = upHeld;
    downNavDown_ = downHeld;
    repeatUp_ = upHeld ? RepeatState{true, 0.0, kMenuRepeatDelaySeconds} : RepeatState{};
    repeatDown_ = downHeld ? RepeatState{true, 0.0, kMenuRepeatDelaySeconds} : RepeatState{};
    leftDown_ = menuLeftHeld(raw);
    rightDown_ = menuRightHeld(raw);
}

MappedInput InputMapper::poll(const RawInput& raw, double frameDeltaSeconds) {
    MappedInput mapped{};
    InputFrame& frame = mapped.gameplay;
    UiInput& ui = mapped.ui;

    const bool leftPrev = leftDown_;
    const bool left = menuLeftHeld(raw);
    frame.moveLeftPressed = left && !leftPrev;
    frame.moveLeftHeld = left;
    leftDown_ = left;

    const bool rightPrev = rightDown_;
    const bool right = menuRightHeld(raw);
    frame.moveRightPressed = right && !rightPrev;
    frame.moveRightHeld = right;
    rightDown_ = right;

    frame.softDropHeld = menuDownHeld(raw);

    const bool rotateCw = raw.arrowUp || raw.keyX;
    frame.rotateCwPressed = rotateCw && !rotateCwDown_;
    rotateCwDown_ = rotateCw;

    const bool rotateCcw = raw.keyZ;
    frame.rotateCcwPressed = rotateCcw && !rotateCcwDown_;
    rotateCcwDown_ = rotateCcw;

    const bool hardDrop = raw.keySpace;
    const bool spacePressed = hardDrop && !hardDropDown_;
    frame.hardDropPressed = spacePressed;
    hardDropDown_ = hardDrop;

    const bool hold = raw.keyC || raw.keyLeftShift;
    frame.holdPressed = hold && !holdDown_;
    holdDown_ = hold;

    const bool pause = raw.keyP || raw.keyEscape;
    frame.pausePressed = pause && !pauseDown_;
    pauseDown_ = pause;

    // UI navigation: fresh presses plus a modest repeat for vertical lists.
    const bool upHeld = menuUpHeld(raw);
    ui.up = upHeld && !upNavDown_;
    upNavDown_ = upHeld;
    ui.upRepeat = repeatDue(repeatUp_, upHeld, frameDeltaSeconds);

    const bool downHeld = menuDownHeld(raw);
    ui.down = downHeld && !downNavDown_;
    downNavDown_ = downHeld;
    ui.downRepeat = repeatDue(repeatDown_, downHeld, frameDeltaSeconds);

    // Left/right are only used for the two-way restart confirmation; keep them
    // edge-triggered so holding a direction cannot flip YES/NO repeatedly.
    ui.left = left && !leftPrev;
    ui.right = right && !rightPrev;

    const bool enterPressed = raw.keyEnter && !enterDown_;
    enterDown_ = raw.keyEnter;
    const bool altHeld = raw.keyLeftAlt || raw.keyRightAlt;

    ui.confirm = (enterPressed && !altHeld) || spacePressed;
    ui.fullscreen = (raw.keyF11 && !fullscreenDown_) || (altHeld && enterPressed);
    fullscreenDown_ = raw.keyF11;

    ui.back = raw.keyEscape && !escapeDown_;
    escapeDown_ = raw.keyEscape;

    ui.quit = raw.keyQ && !quitDown_;
    quitDown_ = raw.keyQ;

    ui.toggleSound = raw.keyM && !soundDown_;
    soundDown_ = raw.keyM;

    ui.toggleMusic = raw.keyN && !musicDown_;
    musicDown_ = raw.keyN;

    ui.restart = raw.keyR && !restartDown_;
    restartDown_ = raw.keyR;

    ui.mouseClicked = raw.mouseClicked;
    ui.mouseX = raw.mouseX;
    ui.mouseY = raw.mouseY;
    ui.windowFocused = raw.windowFocused;

    return mapped;
}

}  // namespace blockfall
