#include "piece.h"

#include "board.h"

#include <array>
#include <cstddef>

namespace blockfall {
namespace {

constexpr CellPosition rotateCellCw(CellPosition cell, int n) {
    // SRS local-grid CW rotation for an NxN grid (spec): x' = N-1-y, y' = x.
    return CellPosition{n - 1 - cell.y, cell.x};
}

constexpr PieceCells rotateCellsCw(const PieceCells& cells, int n) {
    return PieceCells{{
        rotateCellCw(cells[0], n),
        rotateCellCw(cells[1], n),
        rotateCellCw(cells[2], n),
        rotateCellCw(cells[3], n),
    }};
}

using PieceRotations = std::array<PieceCells, 4>;

constexpr PieceRotations makeRotations(const PieceCells& spawn, int n) {
    const PieceCells right = rotateCellsCw(spawn, n);
    const PieceCells reverse = rotateCellsCw(right, n);
    const PieceCells left = rotateCellsCw(reverse, n);
    return PieceRotations{{spawn, right, reverse, left}};
}

constexpr PieceRotations makeORotations() {
    // O is visually invariant; reuse the same cells for all rotation states.
    const PieceCells spawn{{{1, 0}, {2, 0}, {1, 1}, {2, 1}}};
    return PieceRotations{{spawn, spawn, spawn, spawn}};
}

// Spawn orientations are from SPECS.md (SRS local grids, top-left origin).
constexpr std::array<PieceRotations, 7> kRotations = {{
    makeRotations(PieceCells{{{0, 1}, {1, 1}, {2, 1}, {3, 1}}}, 4),  // I
    makeORotations(),                                                 // O
    makeRotations(PieceCells{{{1, 0}, {0, 1}, {1, 1}, {2, 1}}}, 3),  // T
    makeRotations(PieceCells{{{0, 0}, {0, 1}, {1, 1}, {2, 1}}}, 3),  // J
    makeRotations(PieceCells{{{2, 0}, {0, 1}, {1, 1}, {2, 1}}}, 3),  // L
    makeRotations(PieceCells{{{1, 0}, {2, 0}, {0, 1}, {1, 1}}}, 3),  // S
    makeRotations(PieceCells{{{0, 0}, {1, 0}, {1, 1}, {2, 1}}}, 3),  // Z
}};

constexpr std::size_t typeIndex(TetrominoType type) {
    return static_cast<std::size_t>(type);
}

constexpr std::size_t rotationIndex(Rotation rotation) {
    return static_cast<std::size_t>(rotation);
}

}  // namespace

PieceCells localCells(TetrominoType type, Rotation rotation) {
    return kRotations[typeIndex(type)][rotationIndex(rotation)];
}

PieceCells boardCells(TetrominoType type, Rotation rotation, int x, int y) {
    PieceCells cells = localCells(type, rotation);
    for (CellPosition& cell : cells) {
        cell.x += x;
        cell.y += y;
    }
    return cells;
}

PieceCells boardCells(const Piece& piece) {
    return boardCells(piece.type, piece.rotation, piece.x, piece.y);
}

bool canPlace(const Board& board, TetrominoType type, Rotation rotation, int x, int y) {
    const PieceCells cells = boardCells(type, rotation, x, y);
    for (const CellPosition& cell : cells) {
        if (!board.isInside(cell.x, cell.y) || !board.isEmpty(cell.x, cell.y)) {
            return false;
        }
    }
    return true;
}

bool canPlace(const Board& board, const Piece& piece) {
    return canPlace(board, piece.type, piece.rotation, piece.x, piece.y);
}

Piece spawnPiece(TetrominoType type) {
    // Spec: local-grid origin x = 3, y = 0 (hidden rows) for default 10-column board.
    return Piece{type, Rotation::Spawn, 3, 0};
}

bool canSpawn(const Board& board, TetrominoType type) {
    return canPlace(board, spawnPiece(type));
}

Rotation rotateCw(Rotation rotation) {
    switch (rotation) {
        case Rotation::Spawn:
            return Rotation::Right;
        case Rotation::Right:
            return Rotation::Reverse;
        case Rotation::Reverse:
            return Rotation::Left;
        case Rotation::Left:
            return Rotation::Spawn;
    }
    return Rotation::Spawn;
}

Rotation rotateCcw(Rotation rotation) {
    switch (rotation) {
        case Rotation::Spawn:
            return Rotation::Left;
        case Rotation::Left:
            return Rotation::Reverse;
        case Rotation::Reverse:
            return Rotation::Right;
        case Rotation::Right:
            return Rotation::Spawn;
    }
    return Rotation::Spawn;
}

}  // namespace blockfall
