#include "app_controller.h"

#include <algorithm>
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
    pending.pausePressed |= frame.pausePressed;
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
    input.pausePressed = false;
}

void resetTransientUi(UiViewState& ui) {
    ui.newRecord = false;
    ui.statusLine.clear();
    ui.statusSecondsLeft = 0.0;
    ui.levelUpSecondsLeft = 0.0;
    ui.flashSecondsLeft = 0.0;
    ui.flashAlpha = 0.0;
}

void beginNewRun(Game& game, UiViewState& ui, GameMode mode) {
    resetTransientUi(ui);
    game.setRandomSeed();
    game.start(mode);
}

void restartRun(Game& game, UiViewState& ui) {
    resetTransientUi(ui);
    game.setRandomSeed();
    game.restart();
}

void returnToMenu(Game& game, UiViewState& ui) {
    game.returnToMainMenu();
    game.setRandomSeed();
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

AppController::AppController(Game& game, UiViewState& ui, SaveData& save)
    : game_(game), ui_(ui), save_(save), previousState_(game.state()) {}

void AppController::updateTimers(double frameDelta) {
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

void AppController::syncSaveFromUi() {
    save_.soundEnabled = ui_.soundEnabled;
    save_.musicEnabled = ui_.musicEnabled;
    save_.marathonBestScore = ui_.bestMarathonScore;
    save_.sprintBestTimeMs = ui_.bestSprintTimeMs;
    save_.sprintHasBestTime = ui_.hasBestSprintTime;
    saveDirty_ = true;
}

void AppController::applyResultRecords() {
    ui_.newRecord = false;
    if (game_.state() == GameState::GameOver && game_.mode() == GameMode::Marathon) {
        if (game_.stats().score > ui_.bestMarathonScore) {
            ui_.bestMarathonScore = game_.stats().score;
            ui_.newRecord = true;
        }
        return;
    }
    if (game_.state() == GameState::Completed && game_.mode() == GameMode::Sprint) {
        const int timeMs = static_cast<int>(game_.elapsedSeconds() * 1000.0);
        if (!ui_.hasBestSprintTime || timeMs < ui_.bestSprintTimeMs) {
            ui_.bestSprintTimeMs = timeMs;
            ui_.hasBestSprintTime = true;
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

FrameOutcome AppController::handleFrame(UiInput uiInput, const InputFrame& gameplayInput) {
    const GameState stateBefore = game_.state();
    if (stateBefore != previousState_) {
        // Fresh transition: avoid accidental activation from held keys.
        clearPending(pending_);
        if (stateBefore == GameState::Paused) {
            ui_.pauseIndex = 0;
            ui_.pauseRestartConfirm = false;
            ui_.pauseRestartConfirmIndex = 1;
        }
        if (stateBefore == GameState::GameOver || stateBefore == GameState::Completed) {
            ui_.resultIndex = 0;
            applyResultRecords();
            syncSaveFromUi();
        }
        previousState_ = stateBefore;
    }

    if (stateBefore == GameState::MainMenu) {
        if (uiInput.toggleSound) {
            ui_.soundEnabled = !ui_.soundEnabled;
            syncSaveFromUi();
        }
        if (uiInput.toggleMusic) {
            ui_.musicEnabled = !ui_.musicEnabled;
            syncSaveFromUi();
        }
        if (uiMainMenuMarathonHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 0;
        } else if (uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
            ui_.mainMenuIndex = 1;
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
                beginNewRun(game_, ui_, GameMode::Marathon);
                clearPending(pending_);
                previousState_ = game_.state();
            } else if (uiMainMenuSprintHit(uiInput.mouseX, uiInput.mouseY)) {
                ui_.mainMenuIndex = 1;
                beginNewRun(game_, ui_, GameMode::Sprint);
                clearPending(pending_);
                previousState_ = game_.state();
            }
        } else if (uiInput.confirm) {
            const GameMode mode =
                (ui_.mainMenuIndex == 0) ? GameMode::Marathon : GameMode::Sprint;
            beginNewRun(game_, ui_, mode);
            clearPending(pending_);
            previousState_ = game_.state();
        } else if (uiInput.quit || uiInput.back) {
            // Escape or Q on main menu quits.
            quitRequested_ = true;
        }
        return FrameOutcome{true};
    }

    if (stateBefore == GameState::Paused) {
        if (uiInput.toggleSound && !ui_.pauseRestartConfirm) {
            ui_.soundEnabled = !ui_.soundEnabled;
            syncSaveFromUi();
        }
        if (uiInput.toggleMusic && !ui_.pauseRestartConfirm) {
            ui_.musicEnabled = !ui_.musicEnabled;
            syncSaveFromUi();
        }
        if (uiInput.restart && !ui_.pauseRestartConfirm) {
            ui_.pauseRestartConfirm = true;
            ui_.pauseRestartConfirmIndex = 0;  // R implies confirm intent; Enter confirms.
        }
        if (!ui_.pauseRestartConfirm) {
            if (uiInput.up || uiInput.upRepeat) ui_.pauseIndex = (ui_.pauseIndex + 3) % 4;
            if (uiInput.down || uiInput.downRepeat) ui_.pauseIndex = (ui_.pauseIndex + 1) % 4;
            if (uiInput.mouseClicked) {
                for (int i = 0; i < 4; ++i) {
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
                        clearPending(pending_);
                        previousState_ = game_.state();
                        break;
                    case 1:  // Restart (confirm)
                        ui_.pauseRestartConfirm = true;
                        ui_.pauseRestartConfirmIndex = 1;  // default No
                        break;
                    case 2:  // Sound
                        ui_.soundEnabled = !ui_.soundEnabled;
                        syncSaveFromUi();
                        break;
                    case 3:  // Main menu
                        returnToMenu(game_, ui_);
                        ui_.pauseIndex = 0;
                        ui_.pauseRestartConfirm = false;
                        clearPending(pending_);
                        previousState_ = game_.state();
                        break;
                    default:
                        break;
                }
            } else if (uiInput.back) {
                game_.resume();
                clearPending(pending_);
                previousState_ = game_.state();
            }
        } else {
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
                    restartRun(game_, ui_);
                    ui_.pauseRestartConfirm = false;
                    ui_.pauseIndex = 0;
                    clearPending(pending_);
                    previousState_ = game_.state();
                } else {
                    ui_.pauseRestartConfirm = false;
                }
            } else if (uiInput.back) {
                ui_.pauseRestartConfirm = false;
            }
        }
        return FrameOutcome{true};
    }

    if (stateBefore == GameState::GameOver || stateBefore == GameState::Completed) {
        if (uiInput.toggleSound) {
            ui_.soundEnabled = !ui_.soundEnabled;
            syncSaveFromUi();
        }
        if (uiInput.toggleMusic) {
            ui_.musicEnabled = !ui_.musicEnabled;
            syncSaveFromUi();
        }
        if (uiInput.restart) {
            restartRun(game_, ui_);
            clearPending(pending_);
            previousState_ = game_.state();
            return FrameOutcome{true};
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
        if (uiInput.confirm) {
            if (ui_.resultIndex == 0) {
                restartRun(game_, ui_);
            } else {
                returnToMenu(game_, ui_);
                ui_.resultIndex = 0;
            }
            clearPending(pending_);
            previousState_ = game_.state();
        } else if (uiInput.back) {
            returnToMenu(game_, ui_);
            ui_.resultIndex = 0;
            clearPending(pending_);
            previousState_ = game_.state();
        }
        return FrameOutcome{true};
    }

    // Playing.
    if (!uiInput.windowFocused) {
        // Don't let gravity or lock delay run while another app has focus.
        game_.pause();
        ui_.pauseIndex = 0;
        ui_.pauseRestartConfirm = false;
        clearPending(pending_);
        previousState_ = game_.state();
        return FrameOutcome{true};
    }

    mergePressed(pending_, gameplayInput);
    copyHeld(pending_, gameplayInput);

    if (uiInput.toggleSound) {
        ui_.soundEnabled = !ui_.soundEnabled;
        syncSaveFromUi();
    }
    if (uiInput.toggleMusic) {
        ui_.musicEnabled = !ui_.musicEnabled;
        syncSaveFromUi();
    }
    if (uiInput.restart) {
        game_.pause();
        ui_.pauseIndex = 1;
        ui_.pauseRestartConfirm = true;
        ui_.pauseRestartConfirmIndex = 0;
        clearPending(pending_);
        previousState_ = game_.state();
        return FrameOutcome{true};
    }
    if (pending_.pausePressed) {
        pending_.pausePressed = false;
        game_.pause();
        ui_.pauseIndex = 0;
        ui_.pauseRestartConfirm = false;
        clearPending(pending_);
        previousState_ = game_.state();
        return FrameOutcome{true};
    }

    if (game_.state() != GameState::Playing) {
        clearPressedEdges(pending_);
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
