#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <random>

namespace blockfall {

class Board;

enum class PieceType : std::uint8_t { I, O, T, J, L, S, Z };

enum class Rotation : std::uint8_t {
    Spawn = 0,
    Right = 1,
    Reverse = 2,
    Left = 3,
};

struct Position {
    int x = 0;
    int y = 0;
};

struct Piece {
    PieceType type = PieceType::I;
    Rotation rotation = Rotation::Spawn;
    Position origin;
};

using PieceCells = std::array<Position, 4>;

inline std::uint8_t cellFor(PieceType type) {
    // Board stores 0 as empty; piece IDs are offset by +1.
    return static_cast<std::uint8_t>(static_cast<std::uint8_t>(type) + 1);
}

PieceCells localCells(PieceType type, Rotation rotation);
PieceCells boardCells(PieceType type, Rotation rotation, int x, int y);
PieceCells boardCells(const Piece& piece);

bool canPlace(const Board& board, PieceType type, Rotation rotation, int x, int y);
bool canPlace(const Board& board, const Piece& piece);

Piece spawnPiece(PieceType type);
bool canSpawn(const Board& board, PieceType type);

Rotation rotateCw(Rotation rotation);
Rotation rotateCcw(Rotation rotation);

struct RotationResult {
    bool success = false;
    bool usedFifthKick = false;  // true when the accepted SRS kick was the 5th test (index 4)
};

// Resolve a rotation with SRS kicks. On success `piece` is updated; on failure it is unchanged.
// The caller must supply a currently placeable piece.
RotationResult tryRotateCwDetailed(const Board& board, Piece& piece);
RotationResult tryRotateCcwDetailed(const Board& board, Piece& piece);
bool tryRotateCw(const Board& board, Piece& piece);
bool tryRotateCcw(const Board& board, Piece& piece);

// Number of upcoming pieces exposed by the next-queue preview.
inline constexpr int kPreviewCount = 5;

// Deterministic seven-bag source. Seeds are injectable for tests and replayable runs.
class PieceQueue {
public:
    explicit PieceQueue(std::uint32_t seed);

    // Consume the next piece; the queue refills so previews stay available.
    PieceType takeNext();

    // The next five pieces, starting with the one takeNext() will return.
    std::array<PieceType, kPreviewCount> preview() const;

private:
    void refill();

    std::mt19937 generator_;
    std::deque<PieceType> pending_;
};

}  // namespace blockfall
