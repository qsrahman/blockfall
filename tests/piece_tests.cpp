#include "piece.h"
#include "board.h"
#include "test_support.h"

#include <algorithm>
#include <array>

namespace {

int tests_run = 0;
int tests_failed = 0;

using blockfall::Board;
using blockfall::CellPosition;
using blockfall::Piece;
using blockfall::PieceCells;
using blockfall::Rotation;
using blockfall::TetrominoType;

constexpr std::array<TetrominoType, 7> kAllTypes = {
    TetrominoType::I, TetrominoType::O, TetrominoType::T, TetrominoType::J,
    TetrominoType::L, TetrominoType::S, TetrominoType::Z,
};

constexpr std::array<Rotation, 4> kAllRotations = {
    Rotation::Spawn,
    Rotation::Right,
    Rotation::Reverse,
    Rotation::Left,
};

bool sameCell(const CellPosition& a, const CellPosition& b) {
    return a.x == b.x && a.y == b.y;
}

bool containsCell(const PieceCells& cells, int x, int y) {
    return std::any_of(cells.begin(), cells.end(), [&](const CellPosition& cell) {
        return cell.x == x && cell.y == y;
    });
}

bool sameCells(PieceCells a, PieceCells b) {
    auto less = [](const CellPosition& lhs, const CellPosition& rhs) {
        if (lhs.y != rhs.y) return lhs.y < rhs.y;
        return lhs.x < rhs.x;
    };
    std::sort(a.begin(), a.end(), less);
    std::sort(b.begin(), b.end(), less);
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (!sameCell(a[i], b[i])) return false;
    }
    return true;
}

int localGridSize(TetrominoType type) {
    return (type == TetrominoType::I || type == TetrominoType::O) ? 4 : 3;
}

void test_orientation_cell_counts_and_bounds() {
    for (TetrominoType type : kAllTypes) {
        for (Rotation rotation : kAllRotations) {
            const PieceCells cells = blockfall::localCells(type, rotation);
            const int n = localGridSize(type);

            for (std::size_t i = 0; i < cells.size(); ++i) {
                BF_TEST(cells[i].x >= 0 && cells[i].x < n);
                BF_TEST(cells[i].y >= 0 && cells[i].y < n);
                for (std::size_t j = i + 1; j < cells.size(); ++j) {
                    BF_TEST(!(cells[i].x == cells[j].x && cells[i].y == cells[j].y));
                }
            }
        }
    }
}

void test_spawn_orientations_match_spec() {
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::I, Rotation::Spawn),
                      PieceCells{{{0, 1}, {1, 1}, {2, 1}, {3, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::O, Rotation::Spawn),
                      PieceCells{{{1, 0}, {2, 0}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::T, Rotation::Spawn),
                      PieceCells{{{1, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::J, Rotation::Spawn),
                      PieceCells{{{0, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::L, Rotation::Spawn),
                      PieceCells{{{2, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::S, Rotation::Spawn),
                      PieceCells{{{1, 0}, {2, 0}, {0, 1}, {1, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(TetrominoType::Z, Rotation::Spawn),
                      PieceCells{{{0, 0}, {1, 0}, {1, 1}, {2, 1}}}));
}

void test_rotation_cycle_returns_to_spawn() {
    for (TetrominoType type : kAllTypes) {
        Rotation r = Rotation::Spawn;
        r = blockfall::rotateCw(r);
        BF_TEST(r == Rotation::Right);
        r = blockfall::rotateCw(r);
        BF_TEST(r == Rotation::Reverse);
        r = blockfall::rotateCw(r);
        BF_TEST(r == Rotation::Left);
        r = blockfall::rotateCw(r);
        BF_TEST(r == Rotation::Spawn);

        // Four CW rotations return to the same geometry.
        BF_TEST(sameCells(blockfall::localCells(type, Rotation::Spawn),
                          blockfall::localCells(type, r)));
    }

    for (TetrominoType type : kAllTypes) {
        Rotation r = Rotation::Spawn;
        r = blockfall::rotateCcw(r);
        BF_TEST(r == Rotation::Left);
        r = blockfall::rotateCcw(r);
        BF_TEST(r == Rotation::Reverse);
        r = blockfall::rotateCcw(r);
        BF_TEST(r == Rotation::Right);
        r = blockfall::rotateCcw(r);
        BF_TEST(r == Rotation::Spawn);

        // Four CCW rotations return to the same geometry.
        BF_TEST(sameCells(blockfall::localCells(type, Rotation::Spawn),
                          blockfall::localCells(type, r)));
    }
}

void test_o_rotation_has_no_visible_change() {
    const PieceCells spawn = blockfall::localCells(TetrominoType::O, Rotation::Spawn);
    BF_TEST(sameCells(spawn, blockfall::localCells(TetrominoType::O, Rotation::Right)));
    BF_TEST(sameCells(spawn, blockfall::localCells(TetrominoType::O, Rotation::Reverse)));
    BF_TEST(sameCells(spawn, blockfall::localCells(TetrominoType::O, Rotation::Left)));
}

void test_spawn_position_and_can_spawn() {
    Board board;

    for (TetrominoType type : kAllTypes) {
        const Piece piece = blockfall::spawnPiece(type);
        BF_TEST(piece.type == type);
        BF_TEST(piece.rotation == Rotation::Spawn);
        BF_TEST(piece.x == 3);
        BF_TEST(piece.y == 0);
        BF_TEST(blockfall::canSpawn(board, type));
        BF_TEST(blockfall::canPlace(board, piece));
    }

    // Spawn uses hidden rows (y=0/1) for these standard spawns.
    const PieceCells tSpawn = blockfall::boardCells(blockfall::spawnPiece(TetrominoType::T));
    BF_TEST(containsCell(tSpawn, 4, 0));
    BF_TEST(containsCell(tSpawn, 3, 1));
    BF_TEST(containsCell(tSpawn, 4, 1));
    BF_TEST(containsCell(tSpawn, 5, 1));
}

void test_can_place_rejects_bounds_and_occupied() {
    Board board;

    // Left/right/bottom out of bounds.
    BF_TEST(!blockfall::canPlace(board, TetrominoType::I, Rotation::Spawn, -1, 0));
    BF_TEST(!blockfall::canPlace(board, TetrominoType::I, Rotation::Spawn, 7, 0));  // I reaches x+3
    BF_TEST(!blockfall::canPlace(board, TetrominoType::O, Rotation::Spawn, 3, 21));

    // Occupied cell overlap.
    const Piece piece = blockfall::spawnPiece(TetrominoType::T);
    const PieceCells cells = blockfall::boardCells(piece);
    board.set(cells[0].x, cells[0].y, 1);  // occupy top cell only
    BF_TEST(!blockfall::canPlace(board, piece));

    // A different position that avoids the occupied cell is still valid.
    BF_TEST(blockfall::canPlace(board, TetrominoType::T, Rotation::Spawn, 3, 1));
}

}  // namespace

int run_piece_tests() {
    tests_run = 0;
    tests_failed = 0;

    test_orientation_cell_counts_and_bounds();
    test_spawn_orientations_match_spec();
    test_rotation_cycle_returns_to_spawn();
    test_o_rotation_has_no_visible_change();
    test_spawn_position_and_can_spawn();
    test_can_place_rejects_bounds_and_occupied();

    std::cout << "piece_tests: " << (tests_run - tests_failed) << "/" << tests_run << " passed\n";
    return tests_failed;
}
