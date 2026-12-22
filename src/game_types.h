#pragma once

namespace blockfall {

inline constexpr double kFixedStepSeconds = 1.0 / 120.0;
inline constexpr double kMaxFrameDeltaSeconds = 0.25;

inline constexpr int kLockDelayMs = 500;
inline constexpr int kLockResetLimit = 15;
inline constexpr int kDasMs = 150;
inline constexpr int kArrMs = 30;
inline constexpr int kSoftDropCellsPerSecond = 60;  // 1 cell per 1/60s
inline constexpr int kSprintLineGoal = 40;

enum class GameMode {
    Marathon,
    Sprint,
};

enum class GameState {
    MainMenu,
    Playing,
    Paused,
    GameOver,
    Completed,
};

struct InputFrame {
    bool moveLeftPressed = false;
    bool moveRightPressed = false;
    bool moveLeftHeld = false;
    bool moveRightHeld = false;
    bool softDropHeld = false;

    bool rotateCwPressed = false;
    bool rotateCcwPressed = false;
    bool hardDropPressed = false;
    bool holdPressed = false;

    bool pausePressed = false;
};

struct GameRules {
    int dasMs = kDasMs;
    int arrMs = kArrMs;
    int lockDelayMs = kLockDelayMs;
    int lockResetLimit = kLockResetLimit;
    int softDropCellsPerSecond = kSoftDropCellsPerSecond;
};

struct GameStats {
    int score = 0;
    int lines = 0;
    int level = 1;
    int combo = -1;  // inactive; first clear in a chain becomes 0
    bool backToBack = false;
};

enum class LineClearKind {
    None,
    Single,
    Double,
    Triple,
    Tetris,
};

struct GameTickEvents {
    bool moved = false;        // horizontal shift from a fresh press (DAS repeats excluded)
    bool softDropped = false;  // at least one cell descended via soft drop
    bool hardDropped = false;
    bool held = false;
    bool rotated = false;
    bool locked = false;
    int linesCleared = 0;
    LineClearKind lineClearKind = LineClearKind::None;
    bool tSpin = false;
    bool tSpinMini = false;
    bool tetrisCleared = false;
    int combo = -1;  // combo index after this tick (-1 inactive)
    bool backToBack = false;
    bool levelUp = false;
    bool gameOver = false;
    bool sprintCompleted = false;
};

}  // namespace blockfall
