#include "input_mapping.h"

#include <algorithm>

namespace blockfall {
namespace {

bool menuUpHeld(const RawInput& raw) { return raw.arrowUp || raw.keyW; }
bool menuDownHeld(const RawInput& raw) { return raw.arrowDown || raw.keyS; }
bool menuLeftHeld(const RawInput& raw) { return raw.arrowLeft || raw.keyA; }
bool menuRightHeld(const RawInput& raw) { return raw.arrowRight || raw.keyD; }

// True on the frame `now` turns on; updates the remembered previous state.
bool risingEdge(bool now, bool& previous) {
    const bool pressed = now && !previous;
    previous = now;
    return pressed;
}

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

    const bool left = menuLeftHeld(raw);
    frame.moveLeftPressed = risingEdge(left, leftDown_);
    frame.moveLeftHeld = left;

    const bool right = menuRightHeld(raw);
    frame.moveRightPressed = risingEdge(right, rightDown_);
    frame.moveRightHeld = right;

    frame.softDropHeld = menuDownHeld(raw);
    frame.rotateCwPressed = risingEdge(raw.arrowUp || raw.keyX, rotateCwDown_);
    frame.rotateCcwPressed = risingEdge(raw.keyZ, rotateCcwDown_);
    frame.hardDropPressed = risingEdge(raw.keySpace, hardDropDown_);
    frame.holdPressed = risingEdge(raw.keyC || raw.keyLeftShift, holdDown_);
    ui.pause = risingEdge(raw.keyP || raw.keyEscape, pauseDown_);

    // UI navigation: fresh presses plus a modest repeat for vertical lists.
    const bool upHeld = menuUpHeld(raw);
    ui.up = risingEdge(upHeld, upNavDown_);
    ui.upRepeat = repeatDue(repeatUp_, upHeld, frameDeltaSeconds);

    const bool downHeld = menuDownHeld(raw);
    ui.down = risingEdge(downHeld, downNavDown_);
    ui.downRepeat = repeatDue(repeatDown_, downHeld, frameDeltaSeconds);

    // Left/right are only used for the two-way restart confirmation; keep them
    // edge-triggered so holding a direction cannot flip YES/NO repeatedly.
    ui.left = frame.moveLeftPressed;
    ui.right = frame.moveRightPressed;

    const bool enterPressed = risingEdge(raw.keyEnter, enterDown_);
    const bool altHeld = raw.keyLeftAlt || raw.keyRightAlt;

    ui.confirm = (enterPressed && !altHeld) || frame.hardDropPressed;
    ui.fullscreen = risingEdge(raw.keyF11, fullscreenDown_) || (altHeld && enterPressed);
    ui.back = risingEdge(raw.keyEscape, escapeDown_);
    ui.quit = risingEdge(raw.keyQ, quitDown_);
    ui.toggleSound = risingEdge(raw.keyM, soundDown_);
    ui.toggleMusic = risingEdge(raw.keyN, musicDown_);
    ui.restart = risingEdge(raw.keyR, restartDown_);

    ui.mouseClicked = raw.mouseClicked;
    ui.mouseX = raw.mouseX;
    ui.mouseY = raw.mouseY;
    ui.windowFocused = raw.windowFocused;

    return mapped;
}

}  // namespace blockfall
