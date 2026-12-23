#include "app_controller.h"

#include <algorithm>
#include <random>
#include <string>
#include <utility>

#include "ui_layout.h"

namespace blockfall {
namespace {

void mergePressed(InputFrame& pending, const InputFrame& frame) {
    pending.moveLeftPressed |= frame.moveLeftPressed;
    pending.moveRightPressed |= frame.moveRightPressed;
    pending.rotateCwPressed |= frame.rotateCwPressed;
    pending.rotateCcwPressed |= frame.rotateCcwPressed;
    pending.hardDropPressed |= frame.hardDropPressed;
    pending.holdPressed |= frame.holdPressed;
}

void copyHeld(InputFrame& pending, const InputFrame& frame) {
    pending.moveLeftHeld = frame.moveLeftHeld;
    pending.moveRightHeld = frame.moveRightHeld;
    pending.softDropHeld = frame.softDropHeld;
}

void clearPending(InputFrame& pending) {
    pending = {};
}

void clearPressedEdges(InputFrame& input) {
    input.moveLeftPressed = false;
    input.moveRightPressed = false;
    input.rotateCwPressed = false;
    input.rotateCcwPressed = false;
    input.hardDropPressed = false;
    input.holdPressed = false;
}

// Time the result screen ignores confirm input after a run ends.
constexpr double kResultInputLockSeconds = 0.5;

void resetTransientUi(UiViewState& ui) {
    ui.newRecord = false;
    ui.statusLine.clear();
    ui.statusSecondsLeft = 0.0;
    ui.levelUpSecondsLeft = 0.0;
    ui.flashSecondsLeft = 0.0;
    ui.flashAlpha = 0.0;
}

void returnToMenu(Game& game, UiViewState& ui) {
    game.returnToMainMenu();
    resetTransientUi(ui);
}

void showStatus(UiViewState& ui, std::string text, double seconds) {
    ui.statusLine = std::move(text);
    ui.statusSecondsLeft = seconds;
}

}  // namespace

TickCues tickCuesFor(const GameTickEvents& events) {
    TickCues cues{};
    cues.moved = events.moved;
    cues.softDropped = events.softDropped;
    cues.hardDropped = events.hardDropped;
    cues.held = events.held;
    cues.rotated = events.rotated;
    // A hard drop already provides its own impact cue; skip the extra lock tick.
    cues.locked = events.locked && !events.hardDropped;
    cues.tSpin = events.tSpin;
    cues.tetrisClear = events.tetrisCleared;
    // T-spin and Tetris cues replace the generic line-clear chime.
    cues.lineClear = events.linesCleared > 0 && !events.tSpin && !events.tetrisCleared;
    cues.levelUp = events.levelUp;
    cues.gameOver = events.gameOver;
    cues.sprintComplete = events.sprintCompleted;
    return cues;
}

std::uint32_t randomSeed() {
    std::random_device rd;
    const std::uint32_t seed = static_cast<std::uint32_t>(rd());
    return seed == 0u ? 1u : seed;
}

AppController::AppController(Game& game, UiViewState& ui, SeedSource seedSource)
    : game_(game),
      ui_(ui),
      seedSource_(seedSource ? std::move(seedSource) : SeedSource(randomSeed)),
      previousState_(game.state()) {}

void AppController::beginNewRun(GameMode mode) {
    resetTransientUi(ui_);
    game_.start(mode, seedSource_());
}

void AppController::restartRun() {
    resetTransientUi(ui_);
    game_.restart(seedSource_());
}

void AppController::updateTimers(double frameDelta) {
    resultInputLockSeconds_ = std::max(0.0, resultInputLockSeconds_ - frameDelta);
    if (ui_.statusSecondsLeft > 0.0) {
        ui_.statusSecondsLeft = std::max(0.0, ui_.statusSecondsLeft - frameDelta);
    }
    if (ui_.levelUpSecondsLeft > 0.0) {
        ui_.levelUpSecondsLeft = std::max(0.0, ui_.levelUpSecondsLeft - frameDelta);
    }
    if (ui_.flashSecondsLeft > 0.0) {
        ui_.flashSecondsLeft = std::max(0.0, ui_.flashSecondsLeft - frameDelta);
        if (ui_.flashSecondsLeft == 0.0) ui_.flashAlpha = 0.0;
    }
}

void AppController::markSaveDirty() {
    saveDirty_ = true;
}

void AppController::applyResultRecords() {
    ui_.newRecord = false;
    if (game_.state() == GameState::GameOver && game_.mode() == GameMode::Marathon) {
        if (game_.stats().score > ui_.save.marathonBestScore) {
            ui_.save.marathonBestScore = game_.stats().score;
            ui_.newRecord = true;
        }
        return;
    }
    if (game_.state() == GameState::Completed && game_.mode() == GameMode::Sprint) {
        const int timeMs = static_cast<int>(game_.elapsedSeconds() * 1000.0);
        if (!ui_.save.sprintHasBestTime || timeMs < ui_.save.sprintBestTimeMs) {
            ui_.save.sprintBestTimeMs = timeMs;
            ui_.save.sprintHasBestTime = true;
            ui_.newRecord = true;
        }
    }
}

void AppController::applyTickFeedback(const GameTickEvents& ev) {
    if (ev.locked) {
        ui_.flashAlpha = 0.10;
        ui_.flashSecondsLeft = 0.06;
    }
    if (ev.linesCleared > 0 || ev.tSpin) {
        std::string text;
        if (ev.tSpin) {
            text = ev.tSpinMini ? "T-SPIN MINI" : "T-SPIN";
        }
        switch (ev.lineClearKind) {
            case LineClearKind::Single:
                text += text.empty() ? "SINGLE" : " SINGLE";
                break;
            case LineClearKind::Double:
                text += text.empty() ? "DOUBLE" : " DOUBLE";
                break;
            case LineClearKind::Triple:
                text += text.empty() ? "TRIPLE" : " TRIPLE";
                break;
            case LineClearKind::Tetris:
                text = "TETRIS";
                break;
            case LineClearKind::None:
                break;
        }
        if (ev.backToBack && (ev.lineClearKind == LineClearKind::Tetris ||
                              (ev.tSpin && !ev.tSpinMini && ev.linesCleared > 0))) {
            text += " B2B";
        }
        if (ev.combo > 0) {
            text += "  COMBO x" + std::to_string(ev.combo);
        }
        if (!text.empty()) {
            showStatus(ui_, text, 1.1);
        }
        ui_.flashAlpha = ev.lineClearKind == LineClearKind::Tetris ? 0.20 : 0.14;
        ui_.flashSecondsLeft = 0.10;
    }
    if (ev.levelUp) {
        ui_.levelUpSecondsLeft = 1.2;
    }
}

void AppController::commitTransition() {
    clearPending(pending_);
    previousState_ = game_.state();
}

void AppController::handleAudioToggles(const UiInput& uiInput) {
    if (uiInput.toggleSound) {
        ui_.save.soundEnabled = !ui_.save.soundEnabled;
        markSaveDirty();
    }
    if (uiInput.toggleMusic) {
        ui_.save.musicEnabled = !ui_.save.musicEnabled;
        markSaveDirty();
    }
}

void AppController::onStateEntered(GameState state) {
    // Fresh transition: avoid accidental activation from held keys.
    clearPending(pending_);
    if (state == GameState::Paused) {
        ui_.pauseIndex = 0;
        ui_.pauseRestartConfirm = false;
        ui_.pauseRestartConfirmIndex = 1;
    }
    if (state == GameState::GameOver || state == GameState::Completed) {
        ui_.resultIndex = 0;
        resultInputLockSeconds_ = kResultInputLockSeconds;
        applyResultRecords();
        markSaveDirty();
    }
    previousState_ = state;
}

void AppController::pauseGame(bool restartConfirm) {
    game_.pause();
    ui_.pauseIndex = restartConfirm ? 1 : 0;
    ui_.pauseRestartConfirm = restartConfirm;
    if (restartConfirm) {
        ui_.pauseRestartConfirmIndex = 0;
    }
    commitTransition();
}

FrameOutcome AppController::handleFrame(UiInput uiInput, const InputFrame& gameplayInput) {
    const GameState stateBefore = game_.state();
    if (stateBefore != previousState_) {
        onStateEntered(stateBefore);
    }

    switch (stateBefore) {
        case GameState::MainMenu:
            handleMainMenu(uiInput);
            return FrameOutcome{true};
        case GameState::Paused:
            handlePaused(uiInput);
            return FrameOutcome{true};
        case GameState::GameOver:
        case GameState::Completed:
            handleResult(uiInput);
            return FrameOutcome{true};
        case GameState::Playing:
            return handlePlaying(uiInput, gameplayInput);
    }
    return FrameOutcome{true};
}

void AppController::handleMainMenu(UiInput uiInput) {
    handleAudioToggles(uiInput);

    // Hover selects only when the pointer moves, so a parked cursor can't override the keyboard.
    const bool pointerMoved = uiInput.mouseX != lastMouseX_ || uiInput.mouseY != lastMouseY_;
    lastMouseX_ = uiInput.mouseX;
    lastMouseY_ = uiInput.mouseY;
    if (pointerMoved) {
        if (uiMainMenuMarathonHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 0;
        } else if (uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 1;
        }
    }
    if (uiInput.up || uiInput.upRepeat) {
        ui_.mainMenuIndex = (ui_.mainMenuIndex + 2 - 1) % 2;
    }
    if (uiInput.down || uiInput.downRepeat) {
        ui_.mainMenuIndex = (ui_.mainMenuIndex + 1) % 2;
    }

    if (uiInput.mouseClicked) {
        if (uiMainMenuMarathonHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 0;
        } else if (uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 1;
        } else {
            return;
        }
        uiInput.confirm = true;
    }

    if (uiInput.confirm) {
        beginNewRun(ui_.mainMenuIndex == 0 ? GameMode::Marathon : GameMode::Sprint);
        commitTransition();
    } else if (uiInput.quit || uiInput.back) {
        // Escape or Q on main menu quits.
        quitRequested_ = true;
    }
}

void AppController::handlePaused(UiInput uiInput) {
    if (!ui_.pauseRestartConfirm) {
        handleAudioToggles(uiInput);
        if (uiInput.restart) {
            ui_.pauseRestartConfirm = true;
            ui_.pauseRestartConfirmIndex = 0;  // R implies confirm intent; Enter confirms.
        }
    }

    if (!ui_.pauseRestartConfirm) {
        if (uiInput.up || uiInput.upRepeat) ui_.pauseIndex = (ui_.pauseIndex + kPauseItemCount - 1) % kPauseItemCount;
        if (uiInput.down || uiInput.downRepeat) ui_.pauseIndex = (ui_.pauseIndex + 1) % kPauseItemCount;
        if (uiInput.mouseClicked) {
            for (int i = 0; i < kPauseItemCount; ++i) {
                if (uiPauseItemHit(i, uiInput.mouseX, uiInput.mouseY)) {
                    ui_.pauseIndex = i;
                    uiInput.confirm = true;  // reuse confirm path
                    break;
                }
            }
        }
        if (uiInput.confirm) {
            switch (ui_.pauseIndex) {
                case 0:  // Resume
                    game_.resume();
                    commitTransition();
                    break;
                case 1:  // Restart (confirm)
                    ui_.pauseRestartConfirm = true;
                    ui_.pauseRestartConfirmIndex = 1;  // default No
                    break;
                case 2:  // Sound
                    ui_.save.soundEnabled = !ui_.save.soundEnabled;
                    markSaveDirty();
                    break;
                case 3:  // Music
                    ui_.save.musicEnabled = !ui_.save.musicEnabled;
                    markSaveDirty();
                    break;
                case 4:  // Main menu
                    returnToMenu(game_, ui_);
                    ui_.pauseIndex = 0;
                    ui_.pauseRestartConfirm = false;
                    commitTransition();
                    break;
                default:
                    break;
            }
        } else if (uiInput.back) {
            game_.resume();
            commitTransition();
        }
        return;
    }

    if (uiInput.up || uiInput.down || uiInput.left || uiInput.right) {
        ui_.pauseRestartConfirmIndex = 1 - ui_.pauseRestartConfirmIndex;
    }
    if (uiInput.mouseClicked) {
        if (uiPauseConfirmHit(0, uiInput.mouseX, uiInput.mouseY)) {
            ui_.pauseRestartConfirmIndex = 0;
            uiInput.confirm = true;
        } else if (uiPauseConfirmHit(1, uiInput.mouseX, uiInput.mouseY)) {
            ui_.pauseRestartConfirmIndex = 1;
            uiInput.confirm = true;
        }
    }
    if (uiInput.confirm) {
        if (ui_.pauseRestartConfirmIndex == 0) {
            restartRun();
            ui_.pauseRestartConfirm = false;
            ui_.pauseIndex = 0;
            commitTransition();
        } else {
            ui_.pauseRestartConfirm = false;
        }
    } else if (uiInput.back) {
        ui_.pauseRestartConfirm = false;
    }
}

void AppController::handleResult(UiInput uiInput) {
    handleAudioToggles(uiInput);
    if (resultInputLockSeconds_ > 0.0) {
        // Keys still held or mashed when the run ended (Space = hard drop = confirm) must not
        // skip the result screen.
        uiInput.confirm = false;
        uiInput.mouseClicked = false;
    }
    if (uiInput.restart) {
        restartRun();
        commitTransition();
        return;
    }
    if (uiInput.up || uiInput.upRepeat || uiInput.down || uiInput.downRepeat) {
        ui_.resultIndex = 1 - ui_.resultIndex;
    }
    if (uiInput.mouseClicked) {
        if (uiResultItemHit(0, uiInput.mouseX, uiInput.mouseY)) {
            ui_.resultIndex = 0;
            uiInput.confirm = true;
        } else if (uiResultItemHit(1, uiInput.mouseX, uiInput.mouseY)) {
            ui_.resultIndex = 1;
            uiInput.confirm = true;
        }
    }
    if (uiInput.confirm && ui_.resultIndex == 0) {
        restartRun();
        commitTransition();
    } else if (uiInput.confirm || uiInput.back) {
        returnToMenu(game_, ui_);
        ui_.resultIndex = 0;
        commitTransition();
    }
}

FrameOutcome AppController::handlePlaying(const UiInput& uiInput, const InputFrame& gameplayInput) {
    if (!uiInput.windowFocused) {
        // Don't let gravity or lock delay run while another app has focus.
        pauseGame(false);
        return FrameOutcome{true};
    }

    mergePressed(pending_, gameplayInput);
    copyHeld(pending_, gameplayInput);

    handleAudioToggles(uiInput);
    if (uiInput.restart) {
        pauseGame(true);
        return FrameOutcome{true};
    }
    if (uiInput.pause) {
        pauseGame(false);
        return FrameOutcome{true};
    }
    return FrameOutcome{false};
}

bool AppController::stepFixed(double fixedDeltaSeconds, TickCues& cuesOut) {
    game_.update(fixedDeltaSeconds, pending_);
    const GameTickEvents& events = game_.lastTickEvents();
    cuesOut = tickCuesFor(events);
    applyTickFeedback(events);
    clearPressedEdges(pending_);
    if (game_.state() != GameState::Playing) {
        // Entered result state; don't leak old presses.
        clearPending(pending_);
        return false;
    }
    return true;
}

}  // namespace blockfall
