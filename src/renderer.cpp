#include "renderer.h"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>

namespace blockfall {
namespace {

constexpr int kVirtualWidth = 960;
constexpr int kVirtualHeight = 720;

constexpr int kCellSize = 28;
constexpr int kBoardX = 340;
constexpr int kBoardY = 88;

constexpr Color rgb(unsigned char r, unsigned char g, unsigned char b) {
    return Color{r, g, b, 255};
}

constexpr Color kBackground = rgb(11, 16, 32);
constexpr Color kPanel = rgb(21, 29, 49);
constexpr Color kBorder = rgb(53, 69, 99);
constexpr Color kGrid = rgb(38, 51, 77);
constexpr Color kText = rgb(237, 243, 255);
constexpr Color kMutedText = rgb(154, 169, 197);
constexpr Color kAccent = rgb(88, 216, 232);
constexpr Color kDanger = rgb(255, 101, 122);

constexpr std::array<Color, 7> kPieceColors = { {
    rgb(66, 217, 232),   // I
    rgb(244, 211, 79),   // O
    rgb(181, 140, 255),  // T
    rgb(86, 139, 255),   // J
    rgb(255, 163, 77),   // L
    rgb(112, 214, 138),  // S
    rgb(255, 102, 119),  // Z
} };

Font gFont{};
bool gFontLoaded = false;
RenderTexture2D gVirtualTarget{};

Color colorForType(PieceType type) {
    return kPieceColors[static_cast<std::size_t>(type)];
}

Color colorForCell(Board::Cell cell) {
    if (cell == Board::kEmpty || cell > static_cast<Board::Cell>(kPieceColors.size())) {
        return kGrid;
    }
    return colorForType(static_cast<PieceType>(cell - 1));
}

void drawText(const char* text, int x, int y, int fontSize, Color color) {
    if (gFontLoaded) {
        DrawTextEx(gFont, text, Vector2{static_cast<float>(x), static_cast<float>(y)},
                   static_cast<float>(fontSize), 1.0f, color);
    } else {
        DrawText(text, x, y, fontSize, color);
    }
}

void drawCell(int x, int y, Color color) {
    DrawRectangle(x + 1, y + 1, kCellSize - 2, kCellSize - 2, color);
    DrawRectangleLines(x, y, kCellSize, kCellSize, kGrid);
}

void drawPreviewCell(int x, int y, int size, Color color) {
    DrawRectangle(x + 1, y + 1, size - 2, size - 2, color);
    DrawRectangleLines(x, y, size, size, kGrid);
}

void drawPiecePreview(PieceType type, int centerX, int centerY, int cellSize, Color color) {
    const PieceCells cells = localCells(type, Rotation::Spawn);
    int minX = cells[0].x;
    int maxX = cells[0].x;
    int minY = cells[0].y;
    int maxY = cells[0].y;
    for (const Position& cell : cells) {
        minX = std::min(minX, cell.x);
        maxX = std::max(maxX, cell.x);
        minY = std::min(minY, cell.y);
        maxY = std::max(maxY, cell.y);
    }

    const int width = (maxX - minX + 1) * cellSize;
    const int height = (maxY - minY + 1) * cellSize;
    const int originX = centerX - width / 2 - minX * cellSize;
    const int originY = centerY - height / 2 - minY * cellSize;
    for (const Position& cell : cells) {
        drawPreviewCell(originX + cell.x * cellSize, originY + cell.y * cellSize, cellSize, color);
    }
}

void drawBoardPiece(const Piece& piece, Color color) {
    for (const Position& cell : boardCells(piece)) {
        if (cell.y < kHiddenRows || cell.y >= Board::height()) {
            continue;
        }
        drawCell(kBoardX + cell.x * kCellSize, kBoardY + (cell.y - kHiddenRows) * kCellSize,
                 color);
    }
}

void drawBoard(const Game& game) {
    DrawRectangleLinesEx(Rectangle{332, 78, 296, 580}, 2, kBorder);
    DrawRectangle(kBoardX, kBoardY, kCellSize * kBoardWidth, kCellSize * kVisibleRows, kPanel);

    for (int row = 0; row < kVisibleRows; ++row) {
        for (int col = 0; col < kBoardWidth; ++col) {
            DrawRectangleLines(kBoardX + col * kCellSize, kBoardY + row * kCellSize, kCellSize,
                               kCellSize, kGrid);
        }
    }

    for (int boardY = kHiddenRows; boardY < Board::height(); ++boardY) {
        const int screenY = kBoardY + (boardY - kHiddenRows) * kCellSize;
        for (int x = 0; x < Board::width(); ++x) {
            const Board::Cell cell = game.board().at(x, boardY);
            if (cell != Board::kEmpty) {
                drawCell(kBoardX + x * kCellSize, screenY, colorForCell(cell));
            }
        }
    }

    const Piece& active = game.activePiece();
    drawBoardPiece(game.ghostPiece(), Fade(colorForType(active.type), 0.28f));
    drawBoardPiece(active, colorForType(active.type));
}

void drawHud(const Game& game) {
    drawText("BLOCKFALL", 40, 26, 28, kText);
    drawText(game.mode() == GameMode::Marathon ? "MARATHON" : "SPRINT", 410, 32, 20, kAccent);

    DrawRectangleLinesEx(Rectangle{112, 112, 164, 128}, 2, kBorder);
    drawText("HOLD", 128, 124, 18, kMutedText);
    const auto held = game.heldPiece();
    if (!held) {
        drawText("EMPTY", 160, 176, 16, kMutedText);
    } else {
        const Color heldColor =
            game.holdAvailable() ? colorForType(*held) : Fade(colorForType(*held), 0.35f);
        drawPiecePreview(*held, 194, 186, 18, heldColor);
    }
    if (!game.holdAvailable()) {
        drawText("USED", 232, 124, 14, kMutedText);
    }

    DrawRectangleLinesEx(Rectangle{112, 258, 164, 232}, 2, kBorder);
    drawText("CONTROLS", 128, 272, 18, kMutedText);
    drawText("LEFT/RIGHT MOVE", 128, 312, 14, kMutedText);
    drawText("DOWN SOFT DROP", 128, 340, 14, kMutedText);
    drawText("SPACE HARD DROP", 128, 368, 14, kMutedText);
    drawText("UP/X CW ROTATE", 128, 396, 14, kMutedText);
    drawText("Z CCW ROTATE", 128, 424, 14, kMutedText);
    drawText("C/SHIFT HOLD", 128, 452, 14, kMutedText);

    DrawRectangleLinesEx(Rectangle{684, 112, 164, 258}, 2, kBorder);
    drawText("NEXT", 700, 124, 18, kMutedText);
    const auto preview = game.queue().preview();
    for (std::size_t i = 0; i < preview.size(); ++i) {
        const Color previewColor = i == 0 ? colorForType(preview[i])
                                          : Fade(colorForType(preview[i]), 0.82f);
        drawPiecePreview(preview[i], 766, 174 + static_cast<int>(i) * 38, 14, previewColor);
    }

    DrawRectangleLinesEx(Rectangle{684, 390, 164, 200}, 2, kBorder);
    const GameStats& stats = game.stats();
    char line[64] = {};
    std::snprintf(line, sizeof(line), "SCORE %d", stats.score);
    drawText(line, 700, 410, 18, kText);
    std::snprintf(line, sizeof(line), "LEVEL %d", stats.level);
    drawText(line, 700, 452, 18, kText);
    if (game.mode() == GameMode::Sprint) {
        std::snprintf(line, sizeof(line), "LINES %d/40", game.displayLines());
    } else {
        std::snprintf(line, sizeof(line), "LINES %d", stats.lines);
    }
    drawText(line, 700, 494, 18, kText);
    if (game.mode() == GameMode::Sprint) {
        const int totalTenths = static_cast<int>(game.elapsedSeconds() * 10.0);
        const int minutes = totalTenths / 600;
        const int seconds = (totalTenths / 10) % 60;
        const int tenths = totalTenths % 10;
        std::snprintf(line, sizeof(line), "TIME %02d:%02d.%d", minutes, seconds, tenths);
        drawText(line, 700, 536, 18, kText);
    }

    if (game.state() == GameState::Paused) {
        drawText("P / ESC RESUME", 40, 676, 16, kMutedText);
    } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
        drawText("R RESTART", 40, 676, 16, kMutedText);
    } else {
        drawText("P / ESC PAUSE", 40, 676, 16, kMutedText);
    }
}

void drawOverlay(const Game& game) {
    if (game.state() == GameState::Paused) {
        DrawRectangle(kBoardX, kBoardY, kCellSize * kBoardWidth, kCellSize * kVisibleRows,
                      Fade(kBackground, 0.82f));
        drawText("PAUSED", 392, 350, 32, kAccent);
        drawText("P / ESC TO RESUME", 372, 392, 16, kText);
        return;
    }
    if (game.state() == GameState::GameOver) {
        DrawRectangle(kBoardX, kBoardY, kCellSize * kBoardWidth, kCellSize * kVisibleRows,
                      Fade(kBackground, 0.82f));
        drawText("GAME OVER", 374, 350, 32, kDanger);
        drawText("PRESS R TO RESTART", 360, 392, 16, kText);
        return;
    }
    if (game.state() == GameState::Completed) {
        DrawRectangle(kBoardX, kBoardY, kCellSize * kBoardWidth, kCellSize * kVisibleRows,
                      Fade(kBackground, 0.82f));
        drawText("COMPLETED", 378, 350, 32, kAccent);
        drawText("PRESS R TO RESTART", 360, 392, 16, kText);
    }
}

void drawScene(const Game& game) {
    ClearBackground(kBackground);
    drawBoard(game);
    drawHud(game);
    drawOverlay(game);
}

}  // namespace

void loadRenderer() {
    gFont = LoadFont("assets/fonts/KenneyPixel.ttf");
    gFontLoaded = gFont.texture.id != 0;
    gVirtualTarget = LoadRenderTexture(kVirtualWidth, kVirtualHeight);
}

void drawGame(const Game& game) {
    BeginTextureMode(gVirtualTarget);
    drawScene(game);
    EndTextureMode();

    BeginDrawing();
    ClearBackground(kBackground);

    const float screenWidth = static_cast<float>(GetScreenWidth());
    const float screenHeight = static_cast<float>(GetScreenHeight());
    const float scale = std::min(screenWidth / static_cast<float>(kVirtualWidth),
                                 screenHeight / static_cast<float>(kVirtualHeight));
    const float viewportWidth = static_cast<float>(kVirtualWidth) * scale;
    const float viewportHeight = static_cast<float>(kVirtualHeight) * scale;
    const float offsetX = (screenWidth - viewportWidth) * 0.5f;
    const float offsetY = (screenHeight - viewportHeight) * 0.5f;

    DrawTexturePro(gVirtualTarget.texture,
                   Rectangle{0.0f, 0.0f, static_cast<float>(kVirtualWidth),
                             -static_cast<float>(kVirtualHeight)},
                   Rectangle{offsetX, offsetY, viewportWidth, viewportHeight},
                   Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    EndDrawing();
}

void unloadRenderer() {
    if (gFontLoaded) {
        UnloadFont(gFont);
        gFontLoaded = false;
    }
    if (gVirtualTarget.texture.id != 0) {
        UnloadRenderTexture(gVirtualTarget);
    }
}

}  // namespace blockfall
