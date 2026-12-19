#pragma once

#include <array>
#include <cstdint>

namespace blockfall {

inline constexpr int kBoardWidth = 10;
inline constexpr int kVisibleRows = 20;
inline constexpr int kHiddenRows = 2;
inline constexpr int kBoardHeight = kVisibleRows + kHiddenRows;  // 22

inline constexpr int kPreviewCount = 5;
inline constexpr int kLockDelayMs = 500;
inline constexpr int kLockResetLimit = 15;
inline constexpr int kDasMs = 150;
inline constexpr int kArrMs = 30;
inline constexpr int kSoftDropCellsPerSecond = 60;  // 1 cell per 1/60s
inline constexpr int kSprintLineGoal = 40;

enum class TetrominoType : std::uint8_t {
    I,
    O,
    T,
    J,
    L,
    S,
    Z,
};

enum class Rotation : std::uint8_t {
    Spawn = 0,
    Right = 1,
    Reverse = 2,
    Left = 3,
};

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

struct CellPosition {
    int x = 0;
    int y = 0;
};

struct Piece {
    TetrominoType type = TetrominoType::I;
    Rotation rotation = Rotation::Spawn;
    int x = 0;
    int y = 0;
};

using PieceCells = std::array<CellPosition, 4>;

inline std::uint8_t cellFor(TetrominoType type) {
    return static_cast<std::uint8_t>(static_cast<std::uint8_t>(type) + 1);
}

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

}  // namespace blockfall
