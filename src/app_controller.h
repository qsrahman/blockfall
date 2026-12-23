#pragma once

#include <cstdint>
#include <functional>

#include "game.h"
#include "game_types.h"
#include "ui_state.h"

namespace blockfall {

struct UiInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool upRepeat = false;    // held Up/W repeat for vertical menu lists
    bool downRepeat = false;  // held Down/S repeat for vertical menu lists
    bool confirm = false;
    bool back = false;
    bool pause = false;  // P or Escape press (Escape also sets back)
    bool quit = false;
    bool toggleSound = false;
    bool toggleMusic = false;
    bool restart = false;
    bool fullscreen = false;
    bool mouseClicked = false;
    int mouseX = 0;
    int mouseY = 0;
    bool windowFocused = true;
};

struct TickCues {
    bool moved = false;
    bool softDropped = false;
    bool hardDropped = false;
    bool held = false;
    bool rotated = false;
    bool locked = false;
    bool tSpin = false;
    bool lineClear = false;
    bool tetrisClear = false;
    bool levelUp = false;
    bool gameOver = false;
    bool sprintComplete = false;
};

// Maps one simulation tick's events to the SFX cues that should play.
TickCues tickCuesFor(const GameTickEvents& events);

struct FrameOutcome {
    bool uiHandled = false;  // true when the simulation must not advance this frame
};

// Owns the menu/pause/result state machine and per-frame UI transitions. It has
// no raylib dependency, so the transitions can be unit-tested headlessly.
class AppController {
public:
    // Supplies the piece-queue seed for each new run; defaults to std::random_device.
    using SeedSource = std::function<std::uint32_t()>;

    explicit AppController(Game& game, UiViewState& ui, SeedSource seedSource = {});

    void updateTimers(double frameDelta);

    // Handles state entry, menu/pause/result input, and playing-state pause/focus rules.
    FrameOutcome handleFrame(UiInput uiInput, const InputFrame& gameplayInput);

    // Advances one fixed gameplay tick, updates feedback, and collects SFX cues.
    // Returns false when the tick ended the Playing state.
    bool stepFixed(double fixedDeltaSeconds, TickCues& cuesOut);

    const InputFrame& pending() const { return pending_; }
    bool quitRequested() const { return quitRequested_; }
    bool saveDirty() const { return saveDirty_; }
    void clearSaveDirty() { saveDirty_ = false; }

private:
    void handleMainMenu(UiInput uiInput);
    void handlePaused(UiInput uiInput);
    void handleResult(UiInput uiInput);
    FrameOutcome handlePlaying(const UiInput& uiInput, const InputFrame& gameplayInput);
    void handleAudioToggles(const UiInput& uiInput);
    void onStateEntered(GameState state);
    void pauseGame(bool restartConfirm);
    // Drops stale input and records the current state as already handled.
    void commitTransition();
    void markSaveDirty();
    void beginNewRun(GameMode mode);
    void restartRun();
    void applyResultRecords();
    void applyTickFeedback(const GameTickEvents& events);

    Game& game_;
    UiViewState& ui_;
    SeedSource seedSource_;
    InputFrame pending_{};
    GameState previousState_;
    bool quitRequested_ = false;
    bool saveDirty_ = false;
    double resultInputLockSeconds_ = 0.0;  // swallows confirm right after a run ends
    int lastMouseX_ = -1;
    int lastMouseY_ = -1;
};

}  // namespace blockfall
