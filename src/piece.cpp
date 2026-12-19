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

constexpr Position rotateCellCw(Position cell, int n) {
    // SRS local-grid CW rotation for an NxN grid (spec): x' = N-1-y, y' = x.
    return Position{ n - 1 - cell.y, cell.x };
}

constexpr PieceCells rotateCellsCw(const PieceCells& cells, int n) {
    return PieceCells{ {
        rotateCellCw(cells[0], n),
        rotateCellCw(cells[1], n),
        rotateCellCw(cells[2], n),
        rotateCellCw(cells[3], n),
    } };
}

constexpr PieceRotations makeRotations(const PieceCells& spawn, int n) {
    const PieceCells right = rotateCellsCw(spawn, n);
    const PieceCells reverse = rotateCellsCw(right, n);
    const PieceCells left = rotateCellsCw(reverse, n);
    return PieceRotations{ { spawn, right, reverse, left } };
}

constexpr PieceRotations makeORotations() {
    // O is visually invariant; reuse the same cells for all rotation states.
    const PieceCells spawn{ { { 1, 0 }, { 2, 0 }, { 1, 1 }, { 2, 1 } } };
    return PieceRotations{ { spawn, spawn, spawn, spawn } };
}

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

// SRS tables are indexed by source rotation; positive dyUp means "up".
constexpr std::array<KickTests, 4> kJlstzCw = { {
    { { { 0, 0 }, { -1, 0 }, { -1, 1 }, { 0, -2 }, { -1, -2 } } },  // 0 -> R
    { { { 0, 0 }, { 1, 0 }, { 1, -1 }, { 0, 2 }, { 1, 2 } } },      // R -> 2
    { { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, -2 }, { 1, -2 } } },     // 2 -> L
    { { { 0, 0 }, { -1, 0 }, { -1, -1 }, { 0, 2 }, { -1, 2 } } },   // L -> 0
} };

constexpr std::array<KickTests, 4> kJlstzCcw = { {
    { { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, -2 }, { 1, -2 } } },     // 0 -> L
    { { { 0, 0 }, { 1, 0 }, { 1, -1 }, { 0, 2 }, { 1, 2 } } },      // R -> 0
    { { { 0, 0 }, { -1, 0 }, { -1, 1 }, { 0, -2 }, { -1, -2 } } },  // 2 -> R
    { { { 0, 0 }, { -1, 0 }, { -1, -1 }, { 0, 2 }, { -1, 2 } } },   // L -> 2
} };

constexpr std::array<KickTests, 4> kICw = { {
    { { { 0, 0 }, { -2, 0 }, { 1, 0 }, { -2, -1 }, { 1, 2 } } },  // 0 -> R
    { { { 0, 0 }, { -1, 0 }, { 2, 0 }, { -1, 2 }, { 2, -1 } } },  // R -> 2
    { { { 0, 0 }, { 2, 0 }, { -1, 0 }, { 2, 1 }, { -1, -2 } } },  // 2 -> L
    { { { 0, 0 }, { 1, 0 }, { -2, 0 }, { 1, -2 }, { -2, 1 } } },  // L -> 0
} };

constexpr std::array<KickTests, 4> kICcw = { {
    { { { 0, 0 }, { -1, 0 }, { 2, 0 }, { -1, 2 }, { 2, -1 } } },  // 0 -> L
    { { { 0, 0 }, { 2, 0 }, { -1, 0 }, { 2, 1 }, { -1, -2 } } },  // R -> 0
    { { { 0, 0 }, { 1, 0 }, { -2, 0 }, { 1, -2 }, { -2, 1 } } },  // 2 -> R
    { { { 0, 0 }, { -2, 0 }, { 1, 0 }, { -2, -1 }, { 1, 2 } } },  // L -> 2
} };

constexpr std::size_t typeIndex(PieceType type) {
    return static_cast<std::size_t>(type);
}

constexpr std::size_t rotationIndex(Rotation rotation) {
    return static_cast<std::size_t>(rotation);
}

const KickTests& kickTests(PieceType type, Rotation from, bool clockwise) {
    const auto& table = clockwise ? (type == PieceType::I ? kICw : kJlstzCw)
                                  : (type == PieceType::I ? kICcw : kJlstzCcw);
    return table[rotationIndex(from)];
}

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

PieceCells localCells(PieceType type, Rotation rotation) {
    return kRotations[typeIndex(type)][rotationIndex(rotation)];
}

PieceCells boardCells(PieceType type, Rotation rotation, int x, int y) {
    PieceCells cells = localCells(type, rotation);
    for (Position& cell : cells) {
        cell.x += x;
        cell.y += y;
    }
    return cells;
}

PieceCells boardCells(const Piece& piece) {
    return boardCells(piece.type, piece.rotation, piece.origin.x, piece.origin.y);
}

bool canPlace(const Board& board, PieceType type, Rotation rotation, int x, int y) {
    const PieceCells cells = boardCells(type, rotation, x, y);
    for (const Position& cell : cells) {
        if (!board.isEmpty(cell.x, cell.y)) {
            return false;
        }
    }
    return true;
}

bool canPlace(const Board& board, const Piece& piece) {
    return canPlace(board, piece.type, piece.rotation, piece.origin.x, piece.origin.y);
}

Piece spawnPiece(PieceType type) {
    // Spec: spawn grid centered on the board, with y = 0 in the hidden rows.
    constexpr int spawnX = (kBoardWidth - 4) / 2;
    return Piece{ type, Rotation::Spawn, Position{ spawnX, 0 } };
}

bool canSpawn(const Board& board, PieceType type) {
    return canPlace(board, spawnPiece(type));
}

Rotation rotateCw(Rotation rotation) {
    return static_cast<Rotation>((static_cast<std::uint8_t>(rotation) + 1) % 4);
}

Rotation rotateCcw(Rotation rotation) {
    return static_cast<Rotation>((static_cast<std::uint8_t>(rotation) + 3) % 4);
}

bool tryRotateCw(const Board& board, Piece& piece) {
    return rotateWithKicks(board, piece, rotateCw(piece.rotation), true);
}

bool tryRotateCcw(const Board& board, Piece& piece) {
    return rotateWithKicks(board, piece, rotateCcw(piece.rotation), false);
}

void PieceQueue::refill() {
    // Keep the required number of upcoming pieces available.
    const std::size_t target = static_cast<std::size_t>(kPreviewCount);
    while (pending_.size() < target) {
        std::array<PieceType, 7> bag = { {
            PieceType::I, PieceType::O, PieceType::T, PieceType::J,
            PieceType::L, PieceType::S, PieceType::Z,
        } };
        std::shuffle(bag.begin(), bag.end(), generator_);
        for (PieceType type : bag) {
            pending_.push_back(type);
        }
    }
}

PieceQueue::PieceQueue(std::uint32_t seed) : generator_(seed) {
    refill();
}

PieceType PieceQueue::takeNext() {
    const PieceType next = pending_.front();
    pending_.pop_front();
    refill();
    return next;
}

std::array<PieceType, kPreviewCount> PieceQueue::preview() const {
    std::array<PieceType, kPreviewCount> result{};
    for (std::size_t i = 0; i < static_cast<std::size_t>(kPreviewCount); ++i) {
        result[i] = pending_[i];
    }
    return result;
}

}  // namespace blockfall
