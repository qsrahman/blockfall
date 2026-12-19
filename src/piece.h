#pragma once

#include <array>
#include <cstdint>

namespace blockfall {

class Board;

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
    // Board stores 0 as empty; piece IDs are offset by +1.
    return static_cast<std::uint8_t>(static_cast<std::uint8_t>(type) + 1);
}

PieceCells localCells(TetrominoType type, Rotation rotation);
PieceCells boardCells(TetrominoType type, Rotation rotation, int x, int y);
PieceCells boardCells(const Piece& piece);

bool canPlace(const Board& board, TetrominoType type, Rotation rotation, int x, int y);
bool canPlace(const Board& board, const Piece& piece);

Piece spawnPiece(TetrominoType type);
bool canSpawn(const Board& board, TetrominoType type);

Rotation rotateCw(Rotation rotation);
Rotation rotateCcw(Rotation rotation);

}  // namespace blockfall
