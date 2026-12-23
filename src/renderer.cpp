#include "renderer.h"
#include "ui_draw.h"
#include "ui_layout.h"

#include <raylib.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>

#ifndef BLOCKFALL_VERSION
#define BLOCKFALL_VERSION "dev"
#endif

namespace blockfall {
namespace {

using namespace ui;

RenderTexture2D gVirtualTarget{};

constexpr int kBoardX = 340;
constexpr int kBoardY = 88;
constexpr int kVisibleRows = 20;
constexpr int kBoardWidthPx = kCellSize * Board::width();
constexpr int kBoardHeightPx = kCellSize * kVisibleRows;

constexpr Rectangle kHoldPanelRect{112, 112, 164, 124};
constexpr Rectangle kControlsPanelRect{112, 258, 164, 232};
constexpr Rectangle kNextPanelRect{684, 112, 164, 258};
constexpr Rectangle kStatsPanelRect{684, 390, 164, 236};
constexpr Rectangle kBoardFrameRect{332, 78, 296, 580};

constexpr Rectangle toRectangle(const UiRect& rect) {
    return Rectangle{rect.x, rect.y, rect.width, rect.height};
}

constexpr Rectangle kMenuMarathonRect = toRectangle(kMenuMarathonBounds);
constexpr Rectangle kMenuSprintRect = toRectangle(kMenuSprintBounds);

constexpr Rectangle kPausePanelRect = toRectangle(kPausePanelBounds);
constexpr Rectangle kPauseResumeRect = toRectangle(kPauseResumeBounds);
constexpr Rectangle kPauseRestartRect = toRectangle(kPauseRestartBounds);
constexpr Rectangle kPauseSoundRect = toRectangle(kPauseSoundBounds);
constexpr Rectangle kPauseMusicRect = toRectangle(kPauseMusicBounds);
constexpr Rectangle kPauseMenuRect = toRectangle(kPauseMenuBounds);
constexpr Rectangle kPauseConfirmYesRect = toRectangle(kPauseConfirmYesBounds);
constexpr Rectangle kPauseConfirmNoRect = toRectangle(kPauseConfirmNoBounds);

constexpr Rectangle kResultPanelRect = toRectangle(kResultPanelBounds);
constexpr Rectangle kResultRetryRect = toRectangle(kResultRetryBounds);
constexpr Rectangle kResultMenuRect = toRectangle(kResultMenuBounds);

void drawBoardPiece(const Piece& piece, Color color, bool ghost = false) {
    const PieceCells cells = boardCells(piece);
    for (const Position& cell : cells) {
        if (cell.y < kHiddenRows) {
            continue;
        }
        const int screenX = kBoardX + cell.x * kCellSize;
        const int screenY = kBoardY + (cell.y - kHiddenRows) * kCellSize;
        drawCell(screenX, screenY, color, ghost);
    }
}

std::string modeName(GameMode mode) {
    return mode == GameMode::Marathon ? "MARATHON" : "SPRINT " + std::to_string(kSprintLineGoal);
}

void drawBoardFrame() {
    DrawRectangleRec(kBoardFrameRect, rgb(18, 25, 44));
    DrawRectangleLinesEx(kBoardFrameRect, 2.0f, kBorder);

    const Rectangle cellsRect{static_cast<float>(kBoardX), static_cast<float>(kBoardY),
                              static_cast<float>(kBoardWidthPx),
                              static_cast<float>(kBoardHeightPx)};
    DrawRectangleRec(cellsRect, kBoardBackground);
    DrawRectangleLinesEx(cellsRect, 2.0f, rgb(45, 61, 92));

    for (int y = 0; y < kVisibleRows; ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            const int px = kBoardX + x * kCellSize;
            const int py = kBoardY + y * kCellSize;
            DrawRectangleLines(px, py, kCellSize, kCellSize, kGridLine);
        }
    }

    // Small corner brackets on the outer frame.
    constexpr int kCornerLen = 16;
    constexpr int kCornerThick = 3;
    const int left = static_cast<int>(kBoardFrameRect.x);
    const int top = static_cast<int>(kBoardFrameRect.y);
    const int right = static_cast<int>(kBoardFrameRect.x + kBoardFrameRect.width) - kCornerThick;
    const int bottom = static_cast<int>(kBoardFrameRect.y + kBoardFrameRect.height) - kCornerThick;
    DrawRectangle(left, top, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(left, top, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(right + kCornerThick - kCornerLen, top, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(right, top, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(left, bottom, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(left, bottom + kCornerThick - kCornerLen, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(right + kCornerThick - kCornerLen, bottom, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(right, bottom + kCornerThick - kCornerLen, kCornerThick, kCornerLen, kAccent);
}

void drawLockedAndActive(const Game& game) {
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
    drawBoardPiece(game.ghostPiece(), colorForType(active.type), true);
    drawBoardPiece(active, colorForType(active.type), false);
}
constexpr int kPanelInner = 132;

const char* onOff(bool on) {
    return on ? "ON" : "OFF";
}

void formatAudioStatus(char* out, std::size_t size, const UiViewState& ui) {
    std::snprintf(out, size, "M SOUND: %s   N MUSIC: %s", onOff(ui.save.soundEnabled),
                  onOff(ui.save.musicEnabled));
}

Color audioStatusColor(const UiViewState& ui) {
    return (ui.save.soundEnabled && ui.save.musicEnabled) ? kAccentSoft : kMutedText;
}

void formatBestSprintTime(char* out, std::size_t size, const UiViewState& ui) {
    if (ui.save.sprintHasBestTime) {
        formatTime(out, size, static_cast<double>(ui.save.sprintBestTimeMs) / 1000.0);
    } else {
        std::snprintf(out, size, "--:--.--");
    }
}

// Panel header: label, then a divider underneath.
void drawPanelHeader(const Rectangle& panel, const char* title, int labelY) {
    const int x = static_cast<int>(panel.x) + 16;
    drawTextFit(title, x, labelY, 12, 8, kPanelInner, kMutedText);
    drawPanelDivider(x, labelY + 22, kPanelInner);
}

void drawHoldPanel(const Game& game) {
    drawPanel(kHoldPanelRect);
    drawPanelHeader(kHoldPanelRect, "HOLD", 126);
    const auto held = game.heldPiece();
    if (!held) {
        drawTextCenteredFit("EMPTY", Rectangle{112, 158, 164, 54}, 10, 8, kMutedText);
    } else {
        const Color heldColor =
            game.holdAvailable() ? colorForType(*held) : Fade(colorForType(*held), 0.35f);
        drawPiecePreview(*held, 194, 190, 20, heldColor);
    }
    if (!game.holdAvailable()) {
        drawTextCenteredFit("USED", Rectangle{112, 212, 164, 16}, 8, 6, kDanger);
    }
}

void drawControlsPanel() {
    // Two aligned columns: action / keys.
    drawPanel(kControlsPanelRect);
    drawPanelHeader(kControlsPanelRect, "CONTROLS", 272);
    struct ControlHint {
        const char* label;
        const char* keys;
    };
    constexpr ControlHint kHints[] = {
        {"MOVE", "A/D"},      {"ROTATE", "Z/X"}, {"SOFT DROP", "S"},
        {"HARD DROP", "SPC"}, {"HOLD", "C"},     {"PAUSE", "P/ESC"},
    };
    int hintY = 308;
    for (const ControlHint& hint : kHints) {
        // One size for every row: labels and keys together fit the 132px panel at 8px.
        drawTextFit(hint.label, 128, hintY, 8, 8, 84, kMutedText);
        drawTextRightFit(hint.keys, 260, hintY, 8, 8, 48, kAccent);
        hintY += 26;
    }
}

void drawNextPanel(const Game& game) {
    drawPanel(kNextPanelRect);
    drawPanelHeader(kNextPanelRect, "NEXT", 126);
    const auto preview = game.queue().preview();
    for (std::size_t i = 0; i < preview.size(); ++i) {
        const int cellSize = (i == 0) ? 17 : 15;
        const int centerY = 176 + static_cast<int>(i) * 42;
        drawPiecePreview(preview[i], 766, centerY, cellSize, colorForType(preview[i]));
        if (i + 1 < preview.size()) {
            DrawRectangle(712, centerY + 20, 108, 1, kPanelDivider);
        }
    }
}

// Label at labelY with its value drawn valueDy pixels below, inside the stats panel.
void drawStat(const char* label, int labelY, int valueDy, const char* value, int size, int minSize,
              Color color) {
    const int x = static_cast<int>(kStatsPanelRect.x) + 16;
    drawTextFit(label, x, labelY, 9, 7, kPanelInner, kMutedText);
    drawTextFit(value, x, labelY + valueDy, size, minSize, kPanelInner, color);
}

void drawComboStat(const GameStats& stats, int y, int size, int minSize) {
    if (stats.combo > 0) {
        char line[32] = {};
        std::snprintf(line, sizeof(line), "COMBO x%d", stats.combo);
        drawTextFit(line, static_cast<int>(kStatsPanelRect.x) + 16, y, size, minSize, kPanelInner,
                    kAccentSoft);
    }
}

void drawSprintStats(const Game& game, const UiViewState& ui) {
    const int x = static_cast<int>(kStatsPanelRect.x) + 16;
    char buf[32] = {};

    formatTime(buf, sizeof(buf), game.elapsedSeconds());
    drawStat("TIME", 404, 16, buf, 16, 8, kText);
    drawPanelDivider(x, 450, kPanelInner);

    std::snprintf(buf, sizeof(buf), "%d / %d", game.displayLines(), kSprintLineGoal);
    drawStat("LINES", 460, 16, buf, 12, 8, kText);
    const float progress =
        static_cast<float>(game.displayLines()) / static_cast<float>(kSprintLineGoal);
    DrawRectangle(x, 498, kPanelInner, 8, rgb(40, 53, 82));
    DrawRectangle(x, 498, static_cast<int>(kPanelInner * progress), 8, kAccentSoft);
    DrawRectangleLines(x, 498, kPanelInner, 8, kBorder);

    std::snprintf(buf, sizeof(buf), "%d", game.stats().score);
    drawStat("SCORE", 516, 14, buf, 10, 7, kText);

    formatBestSprintTime(buf, sizeof(buf), ui);
    drawStat("BEST", 552, 14, buf, 10, 7, kMutedText);
    drawComboStat(game.stats(), 592, 8, 6);
}

void drawMarathonStats(const Game& game, const UiViewState& ui) {
    const GameStats& stats = game.stats();
    char buf[32] = {};

    std::snprintf(buf, sizeof(buf), "%d", stats.score);
    drawStat("SCORE", 404, 16, buf, 18, 8, kText);
    drawPanelDivider(static_cast<int>(kStatsPanelRect.x) + 16, 452, kPanelInner);

    std::snprintf(buf, sizeof(buf), "%d", stats.level);
    drawStat("LEVEL", 462, 14, buf, 12, 8, kText);

    std::snprintf(buf, sizeof(buf), "%d", stats.lines);
    drawStat("LINES", 500, 14, buf, 12, 8, kText);

    std::snprintf(buf, sizeof(buf), "%d", ui.save.marathonBestScore);
    drawStat("BEST", 540, 14, buf, 10, 7, kMutedText);
    drawComboStat(stats, 584, 8, 6);
}

void drawFooterHints(const Game& game, const UiViewState& ui) {
    const char* hint = "P / ESC  PAUSE";
    if (game.state() == GameState::Paused) {
        hint = "P / ESC  RESUME";
    } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
        hint = "ENTER SELECT   ESC MENU";
    }
    drawTextFit(hint, 40, 676, 11, 8, 480, kMutedText);
    char status[96] = {};
    formatAudioStatus(status, sizeof(status), ui);
    drawTextRightFit(status, 920, 676, 11, 7, 440, audioStatusColor(ui));
}

void drawLevelUpPopup() {
    constexpr int kPopupFont = 20;
    const int textWidth = measureTextWidth("LEVEL UP", kPopupFont);
    const int boxWidth = textWidth + 56;
    const int boxHeight = 56;
    const int x = kBoardX + (kBoardWidthPx - boxWidth) / 2;
    // Below the 25% line-clear callout so simultaneous feedback never overlaps.
    const int y = kBoardY + (kBoardHeightPx * 2) / 5 - boxHeight / 2;
    const Rectangle box{static_cast<float>(x), static_cast<float>(y),
                        static_cast<float>(boxWidth), static_cast<float>(boxHeight)};
    DrawRectangle(x, y, boxWidth, boxHeight, Fade(kBackground, 0.9f));
    DrawRectangleLinesEx(box, 2.0f, kWarning);
    drawTextCentered("LEVEL UP", box, kPopupFont, kWarning);
}

void drawStatusPopup(const std::string& text) {
    const int maxTextWidth = 360;
    const int fontSize = fitFontSize(text.c_str(), 14, 8, maxTextWidth);
    const int width = measureTextWidth(text.c_str(), fontSize);
    const int boxWidth = width + 28;
    const int boxHeight = fontSize + 18;
    const int x = kBoardX + (kBoardWidthPx - boxWidth) / 2;
    // Place line-clear/T-spin/combo callouts around 25% of the board height.
    const int centerY = kBoardY + kBoardHeightPx / 4;
    const int y = centerY - boxHeight / 2;
    DrawRectangle(x, y, boxWidth, boxHeight, Fade(rgb(10, 16, 30), 0.85f));
    DrawRectangleLinesEx(Rectangle{static_cast<float>(x), static_cast<float>(y),
                                   static_cast<float>(boxWidth), static_cast<float>(boxHeight)},
                         1.0f, Fade(kAccentSoft, 0.75f));
    drawText(text.c_str(), x + 14, y + 9, fontSize, kAccentSoft);
}

void drawGameplayHud(const Game& game, const UiViewState& ui) {
    // Header: title on the left, mode badge aligned with the right panels.
    drawTextFit("BLOCKFALL", 40, 30, 18, 12, 240, kText);
    const Rectangle modeBadge{684, 24, 164, 30};
    DrawRectangleRec(modeBadge, kPanel);
    DrawRectangleLinesEx(modeBadge, 1.0f, kBorder);
    drawTextCenteredFit(modeName(game.mode()).c_str(), modeBadge, 11, 8, kAccent);

    drawHoldPanel(game);
    drawControlsPanel();
    drawNextPanel(game);

    drawPanel(kStatsPanelRect);
    if (game.mode() == GameMode::Sprint) {
        drawSprintStats(game, ui);
    } else {
        drawMarathonStats(game, ui);
    }

    drawFooterHints(game, ui);

    if (ui.levelUpSecondsLeft > 0.0) {
        drawLevelUpPopup();
    }
    if (ui.statusSecondsLeft > 0.0 && !ui.statusLine.empty()) {
        drawStatusPopup(ui.statusLine);
    }
    if (ui.flashSecondsLeft > 0.0 && ui.flashAlpha > 0.0) {
        DrawRectangle(kBoardX, kBoardY, kBoardWidthPx, kBoardHeightPx,
                      Fade(RAYWHITE, static_cast<float>(ui.flashAlpha)));
    }
}

void drawMainMenu(const Game& /*game*/, const UiViewState& ui) {
    // Subtle decorative backdrop accents.
    DrawRectangle(0, 0, kVirtualWidth, 6, rgb(21, 29, 49));
    DrawRectangle(0, kVirtualHeight - 6, kVirtualWidth, 6, rgb(21, 29, 49));

    // Title block with shadow + accent rule.
    const int titleSize = 42;
    const int titleWidth = measureTextWidth("BLOCKFALL", titleSize);
    const int titleX = (kVirtualWidth - titleWidth) / 2;
    drawText("BLOCKFALL", titleX + 3, 49, titleSize, rgb(35, 47, 74));
    drawText("BLOCKFALL", titleX, 46, titleSize, kText);
    drawTextCentered("RETRO BLOCK PUZZLE", Rectangle{0, 116, kVirtualWidth, 22}, 10,
                     kMutedText);
    DrawRectangle(kVirtualWidth / 2 - 70, 148, 140, 3, kAccent);

    // Mode cards.
    drawMenuModeCard(kMenuMarathonRect, "MARATHON",
                     "Endless play. Chase your high score.", PieceType::T,
                     ui.mainMenuIndex == 0, ui, kAccent);
    const std::string sprintDescription =
        "Clear " + std::to_string(kSprintLineGoal) + " lines as fast as possible.";
    drawMenuModeCard(kMenuSprintRect, "SPRINT", sprintDescription.c_str(), PieceType::I,
                     ui.mainMenuIndex == 1, ui, kAccentSoft);

    // Record cards.
    char marathonBuf[64] = {};
    std::snprintf(marathonBuf, sizeof(marathonBuf), "%09d", ui.save.marathonBestScore);
    drawMenuRecordCard(Rectangle{228, 418, 244, 86}, "MARATHON BEST", marathonBuf, false,
                       kAccent);

    char sprintBuf[32] = {};
    formatBestSprintTime(sprintBuf, sizeof(sprintBuf), ui);
    drawMenuRecordCard(Rectangle{488, 418, 244, 86}, "SPRINT BEST", sprintBuf,
                       !ui.save.sprintHasBestTime, kAccentSoft);

    // Footer hints.
    drawPanelDivider(300, 548, 360);
    drawTextCentered("UP / DOWN  SELECT     ENTER  START",
                     Rectangle{0, 562, kVirtualWidth, 24}, 10, kText);
    char sound[32] = {};
    char music[32] = {};
    std::snprintf(sound, sizeof(sound), "M  SOUND: %s", onOff(ui.save.soundEnabled));
    std::snprintf(music, sizeof(music), "N  MUSIC: %s", onOff(ui.save.musicEnabled));
    drawTextCentered(sound, Rectangle{0, 594, kVirtualWidth / 2, 24}, 10,
                     ui.save.soundEnabled ? kAccentSoft : kMutedText);
    drawTextCentered(music, Rectangle{kVirtualWidth / 2, 594, kVirtualWidth / 2, 24}, 10,
                     ui.save.musicEnabled ? kAccentSoft : kMutedText);
    drawTextCentered("ESC / Q  QUIT", Rectangle{0, 626, kVirtualWidth, 24}, 9, kMutedText);
    drawTextRightFit("v" BLOCKFALL_VERSION, 920, 676, 10, 8, 200, kMutedText);
}

void drawPauseOverlay(const UiViewState& ui) {
    DrawRectangle(0, 0, kVirtualWidth, kVirtualHeight, kOverlay);
    drawPanel(kPausePanelRect, rgb(24, 33, 56, 250));
    DrawRectangle(static_cast<int>(kPausePanelRect.x), static_cast<int>(kPausePanelRect.y),
                  static_cast<int>(kPausePanelRect.width), 4, kAccent);
    drawTextCentered("PAUSED", Rectangle{kPausePanelRect.x, kPausePanelRect.y + 20,
                                          kPausePanelRect.width, 34},
                     22, kAccent);
    drawPanelDivider(static_cast<int>(kPausePanelRect.x) + 30,
                     static_cast<int>(kPausePanelRect.y) + 68,
                     static_cast<int>(kPausePanelRect.width) - 60);

    if (!ui.pauseRestartConfirm) {
        drawButton(kPauseResumeRect, "RESUME", ui.pauseIndex == 0, ui);
        drawButton(kPauseRestartRect, "RESTART", ui.pauseIndex == 1, ui);
        char soundLabel[32] = {};
        std::snprintf(soundLabel, sizeof(soundLabel), "SOUND: %s", onOff(ui.save.soundEnabled));
        drawButton(kPauseSoundRect, soundLabel, ui.pauseIndex == 2, ui);
        char musicLabel[32] = {};
        std::snprintf(musicLabel, sizeof(musicLabel), "MUSIC: %s", onOff(ui.save.musicEnabled));
        drawButton(kPauseMusicRect, musicLabel, ui.pauseIndex == 3, ui);
        drawButton(kPauseMenuRect, "MAIN MENU", ui.pauseIndex == 4, ui);
        char status[64] = {};
        formatAudioStatus(status, sizeof(status), ui);
        drawTextCenteredFit(status,
                            Rectangle{kPausePanelRect.x, 508, kPausePanelRect.width, 18}, 8, 6,
                            audioStatusColor(ui));
        drawTextCenteredFit("UP/DOWN SELECT  ENTER OK  ESC RESUME",
                            Rectangle{kPausePanelRect.x, 528, kPausePanelRect.width, 18}, 9, 7,
                            kMutedText);
    } else {
        drawTextCenteredFit("RESTART RUN?",
                            Rectangle{kPausePanelRect.x, kPausePanelRect.y + 92,
                                      kPausePanelRect.width, 30},
                            16, 11, kText);
        drawTextCenteredFit("Current run will be lost.",
                            Rectangle{kPausePanelRect.x, kPausePanelRect.y + 130,
                                      kPausePanelRect.width, 20},
                            9, 7, kMutedText);
        drawCompactButton(kPauseConfirmYesRect, "YES", ui.pauseRestartConfirmIndex == 0, ui, kDanger);
        drawCompactButton(kPauseConfirmNoRect, "NO", ui.pauseRestartConfirmIndex == 1, ui, kAccent);
        drawTextCenteredFit("LEFT/RIGHT CHOOSE  ENTER OK  ESC BACK",
                            Rectangle{kPausePanelRect.x, 502, kPausePanelRect.width, 20}, 9, 7,
                            kMutedText);
    }
}

void drawResultOverlay(const Game& game, const UiViewState& ui) {
    DrawRectangle(0, 0, kVirtualWidth, kVirtualHeight, kOverlay);
    drawPanel(kResultPanelRect, rgb(24, 33, 56, 250));

    const bool sprint = game.mode() == GameMode::Sprint;
    const bool success = game.state() == GameState::Completed;
    const char* title = success ? "SPRINT COMPLETE" : "GAME OVER";
    const Color titleColor = success ? kAccentSoft : kDanger;
    DrawRectangle(static_cast<int>(kResultPanelRect.x), static_cast<int>(kResultPanelRect.y),
                  static_cast<int>(kResultPanelRect.width), 4, titleColor);
    drawTextCenteredFit(title,
                        Rectangle{kResultPanelRect.x, kResultPanelRect.y + 24,
                                  kResultPanelRect.width, 34},
                        20, 11, titleColor);
    drawPanelDivider(static_cast<int>(kResultPanelRect.x) + 40,
                     static_cast<int>(kResultPanelRect.y) + 74,
                     static_cast<int>(kResultPanelRect.width) - 80);

    if (ui.newRecord) {
        const Rectangle badge{kResultPanelRect.x + kResultPanelRect.width - 132,
                              kResultPanelRect.y - 14, 116, 26};
        DrawRectangleRec(badge, kWarning);
        DrawRectangleLinesEx(badge, 2.0f, kBackground);
        drawTextCentered("NEW RECORD", badge, 8, kBackground);
    }

    int y = static_cast<int>(kResultPanelRect.y) + 96;
    auto drawRow = [&y](const char* label, const char* value, bool primary, bool muted) {
        const int labelSize = primary ? 10 : 9;
        drawTextFit(label, 304, y + (primary ? 5 : 2), labelSize, 7, 150, kMutedText);
        drawTextRightFit(value, 656, y, primary ? 16 : 12, 8, 320, muted ? kMutedText : kText);
        y += primary ? 54 : 42;
    };

    char line[96] = {};
    if (!sprint) {
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, true, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().level);
        drawRow("LEVEL", line, false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().lines);
        drawRow("LINES", line, false, false);
        std::snprintf(line, sizeof(line), "%d", ui.save.marathonBestScore);
        drawRow("BEST", line, false, true);
    } else if (success) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        drawRow("TIME", timeBuf, true, false);
        std::snprintf(line, sizeof(line), "%d / %d", kSprintLineGoal, kSprintLineGoal);
        drawRow("LINES", line, false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, false, false);
        formatBestSprintTime(line, sizeof(line), ui);
        drawRow("BEST", line, false, true);
    } else {
        std::snprintf(line, sizeof(line), "%d / %d", game.displayLines(), kSprintLineGoal);
        drawRow("LINES", line, true, false);
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        drawRow("TIME", timeBuf, false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, false, false);
    }

    drawCompactButton(kResultRetryRect, "RETRY", ui.resultIndex == 0, ui, kAccent);
    drawCompactButton(kResultMenuRect, "MAIN MENU", ui.resultIndex == 1, ui, kAccent);
    drawTextCenteredFit("UP/DOWN SELECT  ENTER OK  ESC MENU",
                        Rectangle{kResultPanelRect.x, kResultPanelRect.y + 362,
                                  kResultPanelRect.width, 20},
                        9, 7, kMutedText);
    char status[64] = {};
    formatAudioStatus(status, sizeof(status), ui);
    drawTextCenteredFit(status,
                        Rectangle{kResultPanelRect.x, kResultPanelRect.y + 386,
                                  kResultPanelRect.width, 16},
                        8, 7, audioStatusColor(ui));
}

}  // namespace

void loadRenderer() {
    if (gVirtualTarget.texture.id == 0) {
        gVirtualTarget = LoadRenderTexture(kVirtualWidth, kVirtualHeight);
        SetTextureFilter(gVirtualTarget.texture, TEXTURE_FILTER_POINT);
    }
    ui::loadUiFont();
}

void drawFrame(const Game& game, const UiViewState& ui) {
    const Viewport view = computeViewport(GetScreenWidth(), GetScreenHeight());

    BeginTextureMode(gVirtualTarget);
    ClearBackground(ui::kBackground);

    if (game.state() == GameState::MainMenu) {
        drawMainMenu(game, ui);
    } else {
        drawBoardFrame();
        drawLockedAndActive(game);
        drawGameplayHud(game, ui);

        if (game.state() == GameState::Paused) {
            drawPauseOverlay(ui);
        } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
            drawResultOverlay(game, ui);
        }
    }

    EndTextureMode();

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(gVirtualTarget.texture,
                   Rectangle{0.0f, 0.0f, static_cast<float>(gVirtualTarget.texture.width),
                             -static_cast<float>(gVirtualTarget.texture.height)},
                   Rectangle{view.offsetX, view.offsetY, view.width, view.height},
                   Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    EndDrawing();
}

void unloadRenderer() {
    ui::unloadUiFont();
    if (gVirtualTarget.texture.id != 0) {
        UnloadRenderTexture(gVirtualTarget);
        gVirtualTarget = {};
    }
}

}  // namespace blockfall
