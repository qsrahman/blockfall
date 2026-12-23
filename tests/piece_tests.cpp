#include "piece.h"
#include "board.h"
#include "test_support.h"

#include <algorithm>
#include <array>

namespace {

using blockfall::Board;
using blockfall::test::counts;
using blockfall::Position;
using blockfall::Piece;
using blockfall::PieceCells;
using blockfall::Rotation;
using blockfall::PieceType;

constexpr std::array<PieceType, 7> kAllTypes = {
    PieceType::I, PieceType::O, PieceType::T, PieceType::J,
    PieceType::L, PieceType::S, PieceType::Z,
};

constexpr std::array<Rotation, 4> kAllRotations = {
    Rotation::Spawn,
    Rotation::Right,
    Rotation::Reverse,
    Rotation::Left,
};

bool sameCell(const Position& a, const Position& b) {
    return a.x == b.x && a.y == b.y;
}

bool containsCell(const PieceCells& cells, int x, int y) {
    return std::any_of(cells.begin(), cells.end(), [&](const Position& cell) {
        return cell.x == x && cell.y == y;
    });
}

bool sameCells(PieceCells a, PieceCells b) {
    auto less = [](const Position& lhs, const Position& rhs) {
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

int localGridSize(PieceType type) {
    return (type == PieceType::I || type == PieceType::O) ? 4 : 3;
}

void test_orientation_cell_counts_and_bounds() {
    for (PieceType type : kAllTypes) {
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
    BF_TEST(sameCells(blockfall::localCells(PieceType::I, Rotation::Spawn),
                      PieceCells{{{0, 1}, {1, 1}, {2, 1}, {3, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::O, Rotation::Spawn),
                      PieceCells{{{1, 0}, {2, 0}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::T, Rotation::Spawn),
                      PieceCells{{{1, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::J, Rotation::Spawn),
                      PieceCells{{{0, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::L, Rotation::Spawn),
                      PieceCells{{{2, 0}, {0, 1}, {1, 1}, {2, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::S, Rotation::Spawn),
                      PieceCells{{{1, 0}, {2, 0}, {0, 1}, {1, 1}}}));
    BF_TEST(sameCells(blockfall::localCells(PieceType::Z, Rotation::Spawn),
                      PieceCells{{{0, 0}, {1, 0}, {1, 1}, {2, 1}}}));
}

void test_rotation_cycle_returns_to_spawn() {
    for (PieceType type : kAllTypes) {
        Rotation r = Rotation::Spawn;
        r = blockfall::rotateCw(r);
        BF_TEST_EQ(r, Rotation::Right);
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

    for (PieceType type : kAllTypes) {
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
    const PieceCells spawn = blockfall::localCells(PieceType::O, Rotation::Spawn);
    BF_TEST(sameCells(spawn, blockfall::localCells(PieceType::O, Rotation::Right)));
    BF_TEST(sameCells(spawn, blockfall::localCells(PieceType::O, Rotation::Reverse)));
    BF_TEST(sameCells(spawn, blockfall::localCells(PieceType::O, Rotation::Left)));
}

void test_spawn_position_and_can_spawn() {
    Board board;

    for (PieceType type : kAllTypes) {
        const Piece piece = blockfall::spawnPiece(type);
        BF_TEST(piece.type == type);
        BF_TEST(piece.rotation == Rotation::Spawn);
        BF_TEST_EQ(piece.origin.x, 3);
        BF_TEST_EQ(piece.origin.y, 0);
        BF_TEST(blockfall::canPlace(board, blockfall::spawnPiece(type)));
        BF_TEST(blockfall::canPlace(board, piece));
    }

    // Spawn uses hidden rows (y=0/1) for these standard spawns.
    const PieceCells tSpawn = blockfall::boardCells(blockfall::spawnPiece(PieceType::T));
    BF_TEST(containsCell(tSpawn, 4, 0));
    BF_TEST(containsCell(tSpawn, 3, 1));
    BF_TEST(containsCell(tSpawn, 4, 1));
    BF_TEST(containsCell(tSpawn, 5, 1));
}

void test_can_place_rejects_bounds_and_occupied() {
    Board board;

    // Left/right/bottom out of bounds.
    BF_TEST(!blockfall::canPlace(board, PieceType::I, Rotation::Spawn, -1, 0));
    BF_TEST(!blockfall::canPlace(board, PieceType::I, Rotation::Spawn, 7, 0));  // I reaches x+3
    BF_TEST(!blockfall::canPlace(board, PieceType::O, Rotation::Spawn, 3, 21));

    // Occupied cell overlap.
    const Piece piece = blockfall::spawnPiece(PieceType::T);
    const PieceCells cells = blockfall::boardCells(piece);
    board.set(cells[0].x, cells[0].y, 1);  // occupy top cell only
    BF_TEST(!blockfall::canPlace(board, piece));

    // A different position that avoids the occupied cell is still valid.
    BF_TEST(blockfall::canPlace(board, PieceType::T, Rotation::Spawn, 3, 1));
}

}  // namespace

int run_piece_tests() {
    counts().reset();

    test_orientation_cell_counts_and_bounds();
    test_spawn_orientations_match_spec();
    test_rotation_cycle_returns_to_spawn();
    test_o_rotation_has_no_visible_change();
    test_spawn_position_and_can_spawn();
    test_can_place_rejects_bounds_and_occupied();

    std::cout << "piece_tests: " << (counts().run - counts().failed) << "/" << counts().run
              << " assertions passed\n";
    return counts().failed;
}
