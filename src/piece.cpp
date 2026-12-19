#include <algorithm>
#include <array>
#include <cstddef>
#include <random>
#include "piece.h"
#include "board.h"

namespace blockfall {
namespace {

using PieceRotations = std::array<PieceCells, 4>;

struct Kick {
    int dx = 0;
    int dyUp = 0;
};

using KickTests = std::array<Kick, 5>;

/**
 * Rotates a cell within an NxN local grid clockwise.
 * @param cell The cell to rotate.
 * @param n The size of the local grid (NxN).
 * @return The rotated cell position.
 */
constexpr Position rotateCellCw(Position cell, int n) {
    // SRS local-grid CW rotation for an NxN grid (spec): x' = N-1-y, y' = x.
    return Position{ n - 1 - cell.y, cell.x };
}

/**
 * Rotates a set of cells within an NxN local grid clockwise.
 * @param cells The cells to rotate.
 * @param n The size of the local grid (NxN).
 * @return The rotated cells.
 */
constexpr PieceCells rotateCellsCw(const PieceCells& cells, int n) {
    return PieceCells{ {
        rotateCellCw(cells[0], n),
        rotateCellCw(cells[1], n),
        rotateCellCw(cells[2], n),
        rotateCellCw(cells[3], n),
    } };
}

/**
 * Generates all four rotation states for a piece given its spawn cells and local grid size.
 * @param spawn The spawn orientation cells.
 * @param n The size of the local grid (NxN).
 * @return The four rotation states (spawn, right, reverse, left).
 */
constexpr PieceRotations makeRotations(const PieceCells& spawn, int n) {
    const PieceCells right = rotateCellsCw(spawn, n);
    const PieceCells reverse = rotateCellsCw(right, n);
    const PieceCells left = rotateCellsCw(reverse, n);
    return PieceRotations{ { spawn, right, reverse, left } };
}

/**
 * Generates the rotation states for the O piece.
 * @return The four rotation states (all identical for O).
 */
constexpr PieceRotations makeORotations() {
    // O is visually invariant; reuse the same cells for all rotation states.
    const PieceCells spawn{ { { 1, 0 }, { 2, 0 }, { 1, 1 }, { 2, 1 } } };
    return PieceRotations{ { spawn, spawn, spawn, spawn } };
}

/**
 * The rotation states for all seven Tetris pieces.
 * Indexed by PieceType.
 */
// Spawn orientations are from SPECS.md (SRS local grids, top-left origin).
constexpr std::array<PieceRotations, 7> kRotations = { {
    makeRotations(PieceCells{ { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 } } }, 4),  // I
    makeORotations(),                                                            // O
    makeRotations(PieceCells{ { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } } }, 3),  // T
    makeRotations(PieceCells{ { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } } }, 3),  // J
    makeRotations(PieceCells{ { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } } }, 3),  // L
    makeRotations(PieceCells{ { { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } } }, 3),  // S
    makeRotations(PieceCells{ { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } } }, 3),  // Z
} };

/**
 * The SRS wall kick tables for J, L, S, T, Z pieces (clockwise and counter-clockwise).
 * Indexed by source rotation.
 */
// SRS tables are indexed by source rotation; positive dyUp means "up".
constexpr std::array<KickTests, 4> kJlstzCw = { {
    { { { 0, 0 }, { -1, 0 }, { -1, 1 }, { 0, -2 }, { -1, -2 } } },  // 0 -> R
    { { { 0, 0 }, { 1, 0 }, { 1, -1 }, { 0, 2 }, { 1, 2 } } },      // R -> 2
    { { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, -2 }, { 1, -2 } } },     // 2 -> L
    { { { 0, 0 }, { -1, 0 }, { -1, -1 }, { 0, 2 }, { -1, 2 } } },   // L -> 0
} };

/**
 * The SRS wall kick tables for J, L, S, T, Z pieces (counter-clockwise).
 * Indexed by source rotation.
 */
constexpr std::array<KickTests, 4> kJlstzCcw = { {
    { { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, -2 }, { 1, -2 } } },     // 0 -> L
    { { { 0, 0 }, { 1, 0 }, { 1, -1 }, { 0, 2 }, { 1, 2 } } },      // R -> 0
    { { { 0, 0 }, { -1, 0 }, { -1, 1 }, { 0, -2 }, { -1, -2 } } },  // 2 -> R
    { { { 0, 0 }, { -1, 0 }, { -1, -1 }, { 0, 2 }, { -1, 2 } } },   // L -> 2
} };

/**
 * The SRS wall kick tables for the I piece (clockwise).
 * Indexed by source rotation.
 */
constexpr std::array<KickTests, 4> kICw = { {
    { { { 0, 0 }, { -2, 0 }, { 1, 0 }, { -2, -1 }, { 1, 2 } } },  // 0 -> R
    { { { 0, 0 }, { -1, 0 }, { 2, 0 }, { -1, 2 }, { 2, -1 } } },  // R -> 2
    { { { 0, 0 }, { 2, 0 }, { -1, 0 }, { 2, 1 }, { -1, -2 } } },  // 2 -> L
    { { { 0, 0 }, { 1, 0 }, { -2, 0 }, { 1, -2 }, { -2, 1 } } },  // L -> 0
} };

/**
 * The SRS wall kick tables for the I piece (counter-clockwise).
 * Indexed by source rotation.
 */
constexpr std::array<KickTests, 4> kICcw = { {
    { { { 0, 0 }, { -1, 0 }, { 2, 0 }, { -1, 2 }, { 2, -1 } } },  // 0 -> L
    { { { 0, 0 }, { 2, 0 }, { -1, 0 }, { 2, 1 }, { -1, -2 } } },  // R -> 0
    { { { 0, 0 }, { 1, 0 }, { -2, 0 }, { 1, -2 }, { -2, 1 } } },  // 2 -> R
    { { { 0, 0 }, { -2, 0 }, { 1, 0 }, { -2, -1 }, { 1, 2 } } },  // L -> 2
} };

/**
 * Returns the index of a piece type.
 * @param type The piece type.
 * @return The index corresponding to the piece type.
 */
constexpr std::size_t typeIndex(PieceType type) {
    return static_cast<std::size_t>(type);
}

/**
 * Returns the index of a rotation.
 * @param rotation The rotation.
 * @return The index corresponding to the rotation.
 */
constexpr std::size_t rotationIndex(Rotation rotation) {
    return static_cast<std::size_t>(rotation);
}

/**
 * Returns the kick tests for a given piece type and rotation direction.
 * @param type The piece type.
 * @param from The source rotation.
 * @param clockwise True if rotating clockwise, false if counter-clockwise.
 * @return The kick tests for the specified rotation.
 */
const KickTests& kickTests(PieceType type, Rotation from, bool clockwise) {
    const auto& table = clockwise ? (type == PieceType::I ? kICw : kJlstzCw)
                                  : (type == PieceType::I ? kICcw : kJlstzCcw);
    return table[rotationIndex(from)];
}

/**
 * Attempts to rotate a piece with wall kicks.
 * @param board The game board.
 * @param piece The piece to rotate.
 * @param target The target rotation.
 * @param clockwise True if rotating clockwise, false if counter-clockwise.
 * @return True if the rotation was successful, false otherwise.
 */
bool rotateWithKicks(const Board& board, Piece& piece, Rotation target, bool clockwise) {
    if (piece.type == PieceType::O) {
        // O is visually invariant across rotations, so no placement can change.
        piece.rotation = target;
        return true;
    }

    for (const Kick& kick : kickTests(piece.type, piece.rotation, clockwise)) {
        // SRS tables use +Y up; the board uses +Y down.
        const Position candidate{ piece.origin.x + kick.dx, piece.origin.y - kick.dyUp };
        if (canPlace(board, piece.type, target, candidate.x, candidate.y)) {
            piece.rotation = target;
            piece.origin = candidate;
            return true;
        }
    }
    return false;
}

}  // namespace

/**
 * Returns the local cells for a piece type and rotation.
 * @param type The piece type.
 * @param rotation The rotation.
 * @return The local cells for the specified piece and rotation.
 */
PieceCells localCells(PieceType type, Rotation rotation) {
    return kRotations[typeIndex(type)][rotationIndex(rotation)];
}

/**
 * Returns the board cells for a piece type, rotation, and position.
 * @param type The piece type.
 * @param rotation The rotation.
 * @param x The x-coordinate of the piece origin.
 * @param y The y-coordinate of the piece origin.
 * @return The board cells for the specified piece and position.
 */
PieceCells boardCells(PieceType type, Rotation rotation, int x, int y) {
    PieceCells cells = localCells(type, rotation);
    for (Position& cell : cells) {
        cell.x += x;
        cell.y += y;
    }
    return cells;
}

/**
 * Returns the board cells for a piece.
 * @param piece The piece.
 * @return The board cells for the specified piece.
 */
PieceCells boardCells(const Piece& piece) {
    return boardCells(piece.type, piece.rotation, piece.origin.x, piece.origin.y);
}

/**
 * Checks if a piece can be placed on the board at a given position and rotation.
 * @param board The game board.
 * @param type The piece type.
 * @param rotation The rotation.
 * @param x The x-coordinate of the piece origin.
 * @param y The y-coordinate of the piece origin.
 * @return True if the piece can be placed, false otherwise.
 */
bool canPlace(const Board& board, PieceType type, Rotation rotation, int x, int y) {
    const PieceCells cells = boardCells(type, rotation, x, y);
    for (const Position& cell : cells) {
        if (!board.isEmpty(cell.x, cell.y)) {
            return false;
        }
    }
    return true;
}

/**
 * Checks if a piece can be placed on the board.
 * @param board The game board.
 * @param piece The piece.
 * @return True if the piece can be placed, false otherwise.
 */
bool canPlace(const Board& board, const Piece& piece) {
    return canPlace(board, piece.type, piece.rotation, piece.origin.x, piece.origin.y);
}

/**
 * Spawns a new piece of the specified type at the default spawn position.
 * @param type The piece type.
 * @return The newly spawned piece.
 */
Piece spawnPiece(PieceType type) {
    // Spec: spawn grid centered on the board, with y = 0 in the hidden rows.
    constexpr int spawnX = (kBoardWidth - 4) / 2;
    return Piece{ type, Rotation::Spawn, Position{ spawnX, 0 } };
}

/**
 * Checks if a new piece of the specified type can be spawned on the board.
 * @param board The game board.
 * @param type The piece type.
 * @return True if the piece can be spawned, false otherwise.
 */
bool canSpawn(const Board& board, PieceType type) {
    return canPlace(board, spawnPiece(type));
}

/**
 * Rotates a rotation clockwise.
 * @param rotation The current rotation.
 * @return The clockwise rotation.
 */
Rotation rotateCw(Rotation rotation) {
    return static_cast<Rotation>((static_cast<std::uint8_t>(rotation) + 1) % 4);
}

/**
 * Rotates a rotation counter-clockwise.
 * @param rotation The current rotation.
 * @return The counter-clockwise rotation.
 */
Rotation rotateCcw(Rotation rotation) {
    return static_cast<Rotation>((static_cast<std::uint8_t>(rotation) + 3) % 4);
}

/**
 * Attempts to rotate a piece clockwise on the board.
 * @param board The game board.
 * @param piece The piece to rotate.
 * @return True if the rotation was successful, false otherwise.
 */
bool tryRotateCw(const Board& board, Piece& piece) {
    return rotateWithKicks(board, piece, rotateCw(piece.rotation), true);
}

/**
 * Attempts to rotate a piece counter-clockwise on the board.
 * @param board The game board.
 * @param piece The piece to rotate.
 * @return True if the rotation was successful, false otherwise.
 */
bool tryRotateCcw(const Board& board, Piece& piece) {
    return rotateWithKicks(board, piece, rotateCcw(piece.rotation), false);
}

/**
 * Refills the piece queue to maintain the required number of upcoming pieces.
 */
void PieceQueue::refill() {
    // Keep the required number of upcoming pieces available.
    const std::size_t target = static_cast<std::size_t>(kPreviewCount);
    while (pending_.size() < target) {
        std::array<PieceType, 7> bag = { {
            PieceType::I,
            PieceType::O,
            PieceType::T,
            PieceType::J,
            PieceType::L,
            PieceType::S,
            PieceType::Z,
        } };
        std::shuffle(bag.begin(), bag.end(), generator_);
        for (PieceType type : bag) {
            pending_.push_back(type);
        }
    }
}

/**
 * Constructs a piece queue with the specified random seed.
 * @param seed The random seed.
 */
PieceQueue::PieceQueue(std::uint32_t seed) : generator_(seed) {
    refill();
}

/**
 * Takes the next piece from the queue.
 * @return The next piece type.
 */
PieceType PieceQueue::takeNext() {
    const PieceType next = pending_.front();
    pending_.pop_front();
    refill();
    return next;
}

/**
 * Previews the upcoming pieces in the queue.
 * @return An array of the upcoming piece types.
 */
std::array<PieceType, kPreviewCount> PieceQueue::preview() const {
    std::array<PieceType, kPreviewCount> result{};
    for (std::size_t i = 0; i < static_cast<std::size_t>(kPreviewCount); ++i) {
        result[i] = pending_[i];
    }
    return result;
}

}  // namespace blockfall
