#pragma once

#include "board.h"
#include "game_types.h"

namespace blockfall {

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
