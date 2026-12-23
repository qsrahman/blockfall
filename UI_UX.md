# Blockfall — UI/UX Design Specification

**Document status:** Initial UI/UX design  
**Product:** Blockfall  
**Platform:** Desktop (macOS, Windows, Linux)  
**Rendering:** raylib 6.2, 2D drawing  
**Base design viewport:** 960 × 720 (4:3)  
**Input:** Keyboard-first; mouse may be supported for menu buttons  
**Visual direction:** Retro arcade / pixel-art

---

## 1. Design goals

Blockfall should feel like a focused retro arcade game rather than a general-purpose desktop application. The playfield is the primary visual element. Every other UI element exists to communicate useful information without competing with it.

The interface must:

1. Keep the board, active piece, and ghost piece immediately readable.
2. Show the information needed during play without opening secondary screens.
3. Make Marathon and Sprint easy to start and easy to distinguish.
4. Make pause, restart, and return-to-menu actions predictable.
5. Support complete keyboard navigation; mouse support must not be required.
6. Remain legible when the desktop window is resized.
7. Use restrained animation and sound feedback that does not obscure gameplay.
8. Be implementable with raylib drawing primitives and a small amount of UI state.

## 2. Visual direction

### 2.1 Art direction

Use a late-1980s / early-1990s arcade cabinet aesthetic:

- Deep navy background with slightly lighter inset panels.
- Pixel-style typography for the title, headings, labels, and prominent values.
- Crisp rectangular borders and simple one-pixel separators.
- Bright, stable tetromino colors with darker inset edges or highlights.
- Small arcade-inspired labels such as `1UP`, `TOP`, `NEXT`, and `HOLD`, used sparingly.
- No gradients, glass effects, realistic textures, or elaborate animated backgrounds.
- Optional scanlines may be considered after release-quality gameplay is complete. They must be disabled by default if they reduce legibility.

Use original Blockfall branding and original or properly licensed assets. Do not use the Tetris logo, official artwork, or proprietary music.

### 2.2 Color palette

Use the following palette as the default theme. Keep colors centralized in a small `UiColors` structure or constants file; do not scatter color literals through drawing functions.

| Token | Hex | Usage |
|---|---|---|
| `background` | `#0B1020` | Window background |
| `panel` | `#151D31` | Side panels and menu panels |
| `panelRaised` | `#1D2942` | Selected menu item and raised cards |
| `border` | `#354563` | Panel and board outlines |
| `grid` | `#26334D` | Subtle empty-cell grid |
| `text` | `#EDF3FF` | Primary text |
| `mutedText` | `#9AA9C5` | Secondary labels and hints |
| `accent` | `#58D8E8` | Focus, selected controls, and key prompts |
| `warning` | `#FFCA58` | Level-up and important notices |
| `danger` | `#FF657A` | Top-out and destructive action emphasis |
| `ghost` | `#A8B7D4` | Ghost-piece outline/fill with reduced alpha |

Tetromino colors are fixed and consistent in the board, hold preview, and next queue:

| Piece | Color | Hex |
|---|---|---|
| I | Cyan | `#42D9E8` |
| O | Yellow | `#F4D34F` |
| T | Purple | `#B58CFF` |
| J | Blue | `#568BFF` |
| L | Orange | `#FFA34D` |
| S | Green | `#70D68A` |
| Z | Red | `#FF6677` |

Do not rely on color alone for important information. Each piece remains identifiable by its shape. Selected menu items also use a border, marker, and background change rather than color alone.

### 2.3 Typography

Use one redistributable pixel/arcade font for the first release. A bundled font should have a clear license recorded in `assets/ASSETS.md`.

Suggested logical sizes at the 960 × 720 design viewport:

| Use | Size |
|---|---:|
| Small hints / footer | 12–14 px |
| Panel labels | 14–16 px |
| Normal UI text | 18 px |
| Main menu items | 24–28 px |
| Large score / timer | 28–36 px |
| Game title | 40–48 px |

Use uppercase for short labels, not for every instruction or sentence. Align score and timer values consistently; use tabular/monospaced digits where the font supports them.

---

## 3. Window and layout system

### 3.1 Design viewport

- Design the interface around a virtual resolution of **960 × 720**.
- Preserve the 4:3 aspect ratio when the window is resized.
- Render the virtual interface through a raylib `Camera2D` or equivalent scale/offset transform.
- Center the virtual viewport and fill unused space with the `background` color (letterboxing).
- Set a minimum window size of approximately **800 × 600**.
- Reflect the current state in the window title: `Blockfall` on the main menu, `Blockfall - Marathon` / `Blockfall - Sprint` while playing, `Blockfall - Paused`, `Blockfall - Game Over`, and `Blockfall - Sprint Complete`.
- Hide the pointer cursor while actively playing (the playfield has no pointer interaction) and show it again on menus, overlays, and when the window loses focus.
- On macOS, keep the standard application menu with About, Hide, and Quit (`Cmd+Q`); quitting saves and exits cleanly.
- Do not change board dimensions or cell coordinates when resizing.
- Keep all UI measurements in logical viewport coordinates; avoid calculating independent scales for every widget.

At the base viewport, the playfield is 10 columns × 20 visible rows with 28 px cells, giving a 280 × 560 px visible board. The two hidden spawn rows are not drawn.

### 3.2 Shared layout grid

Use these approximate gameplay bounds:

| Element | Logical bounds |
|---|---|
| Header | x=40, y=22, w=880, h=42 |
| Hold panel | x=112, y=112, w=164, h=124 |
| Left hint panel | x=112, y=258, w=164, h=232 |
| Board frame | x=332, y=78, w=296, h=580 |
| Board cells | x=340, y=88, w=280, h=560 |
| Next panel | x=684, y=112, w=164, h=258 |
| Statistics panel | x=684, y=390, w=164, h=200 |
| Footer hints | x=40, y=674, w=880, h=24 |

The bounds are a starting layout, not a reason to hardcode every coordinate in drawing functions. Define a small `UiLayout` value or calculate the rectangles in one place. Keep the board centered even if side-panel contents change.

### 3.3 Panel treatment

- Use `panel` fill and a one- or two-pixel `border` outline.
- Panel headings sit at the top-left with consistent padding.
- Use a small horizontal divider between heading and content when needed.
- Avoid rounded cards; square corners reinforce the arcade look.
- Use a selected/focused treatment only on interactive elements.

---

## 4. Gameplay screen

The gameplay screen is the most important screen and should be visible immediately after selecting a mode.

### 4.1 Gameplay wireframe

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│ BLOCKFALL                                      MARATHON                 [M] │
│                                                                              │
│  ┌──────────────┐       ┌──────────────────────────┐       ┌──────────────┐  │
│  │ HOLD         │       │                          │       │ NEXT         │  │
│  │              │       │  ┌────────────────────┐  │       │              │  │
│  │   [piece]    │       │  │                    │  │       │   [piece]    │  │
│  │              │       │  │                    │  │       │   [piece]    │  │
│  └──────────────┘       │  │                    │  │       │   [piece]    │  │
│                         │  │                    │  │       │   [piece]    │  │
│  ┌──────────────┐       │  │                    │  │       │   [piece]    │  │
│  │ CONTROLS     │       │  │                    │  │       └──────────────┘  │
│  │ ← →  MOVE    │       │  │                    │  │                         │
│  │ ↑ / X ROTATE│       │  │                    │  │       ┌──────────────┐  │
│  │ Z   ROTATE  │       │  │                    │  │       │ SCORE        │  │
│  │ ↓   SOFT    │       │  │                    │  │       │ 000012340    │  │
│  │ SPC HARD    │       │  │                    │  │       │ LEVEL   04  │  │
│  │ C   HOLD    │       │  │                    │  │       │ LINES   28  │  │
│  └──────────────┘       │  │                    │  │       │ BEST ...    │  │
│                         │  └────────────────────┘  │       └──────────────┘  │
│                         └──────────────────────────┘                         │
│                                                                              │
│             [P / ESC] PAUSE               [M] SOUND   [N] MUSIC              │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 4.2 Board

- The board must be the dominant visual element.
- Draw a dark board background, subtle grid lines, and a clear outer border.
- Draw locked minos with a stable tetromino color and crisp faceted gem-style shading (bright upper-left facet, darker lower-right corner, thin dark outline) for the arcade-block look.
- Draw the ghost before the active piece. Use a translucent fill or outlined cells; it must remain distinguishable from locked cells.
- Draw the active piece at full brightness.
- Keep the spawn area hidden. Do not draw active-piece minos that are above the visible row boundary.
- Avoid large particle effects over the board. Brief line-clear flashes must not conceal the resulting stack.

### 4.3 Hold panel

- Label: `HOLD`.
- Show one piece, centered in a fixed preview region.
- When hold is unavailable for the current piece, dim the preview and/or show a small `USED` label.
- When empty, show a subdued placeholder rather than leaving the panel visually ambiguous.

### 4.4 Next queue panel

- Label: `NEXT`.
- Show the next **five** pieces in a vertical list.
- Keep preview cells at a consistent size and center each piece within its row.
- The first upcoming piece may be slightly more prominent; do not animate the queue continuously.
- The queue panel must not move when a piece is consumed. Preview rows remain fixed.

### 4.5 Statistics panel

Show only relevant statistics for the current mode:

**Marathon**

- Score (largest value and most prominent statistic).
- Level.
- Lines cleared.
- Best score.
- Optional current combo indicator while a combo is active.

**Sprint**

- Elapsed time (largest value and most prominent statistic).
- Lines cleared, displayed as `NN / 40` with a compact progress bar.
- Score.
- Best completion time.

Format Sprint time as `M:SS.hh` or `MM:SS.hh`, using hundredths of a second. The display may update every frame, but the underlying timer must come from the deterministic game timing model and pause correctly.

### 4.6 Mode identity

Show `MARATHON` or `SPRINT 40` in the top header. Sprint should not look like a separate game; only the header and relevant statistics change.

### 4.7 In-game visual feedback

Use short, low-distraction feedback:

- Piece lock: subtle one-frame or short-duration brightness response.
- Single/double/triple line clear: brief row flash and compact `SINGLE`, `DOUBLE`, or `TRIPLE` label centered around 25% of the board height.
- Four-line clear: stronger but brief `TETRIS` callout.
- T-spin: show `T-SPIN` or `T-SPIN MINI` with the line-clear label.
- Combo: show `COMBO xN` briefly; do not let it cover the active piece.
- Level increase: brief `LEVEL UP` notice centered around 40% of the board height (below line-clear callouts, which sit at 25%).
- Sprint completion: transition to the results overlay after the 40th line has been processed.

All visual effects are presentation-only. They must not change collision, lock, gravity, score, or line-clear timing.

---

## 5. Main menu

### 5.1 Purpose

The main menu should let the player start either mode in one action, understand the controls, and see local records without navigating through several screens.

### 5.2 Main menu wireframe

```text
┌──────────────────────────────────────────────────────────────────────────────┐
│                                                                              │
│                           B L O C K F A L L                                  │
│                     RETRO BLOCK PUZZLE / ARCADE                              │
│                                                                              │
│             ┌────────────────────────────────────────────┐                   │
│             │  >  MARATHON                                │                   │
│             │     Endless play; chase your high score     │                   │
│             ├────────────────────────────────────────────┤                   │
│             │     SPRINT                                  │                   │
│             │     Clear 40 lines as fast as possible      │                   │
│             └────────────────────────────────────────────┘                   │
│                                                                              │
│             ┌──────────────────────┐  ┌──────────────────────┐               │
│             │ MARATHON BEST        │  │ SPRINT BEST          │               │
│             │ 000123450            │  │ 02:14.38             │               │
│             └──────────────────────┘  └──────────────────────┘               │
│                                                                              │
│                   ↑ / ↓ SELECT     ENTER START                              │
│            M SOUND ON/OFF   N MUSIC ON/OFF   ESC / Q QUIT                   │
│                                                                              │
└──────────────────────────────────────────────────────────────────────────────┘
```

### 5.3 Main menu behavior

- Present two large selectable entries: `MARATHON` and `SPRINT`.
- Default selection: Marathon.
- Up/Down or W/S changes selection.
- Enter starts the selected mode immediately.
- Escape or Q requests application exit. Closing the window remains available through the normal desktop window controls.
- M toggles master sound on/off; N independently toggles background music; show clear `SOUND: ON/OFF` and `MUSIC: ON/OFF` indicators.
- Show the best Marathon score and best Sprint time in compact record panels.
- Show the app version (for example, `v1.0.0`) in the bottom-right corner.
- Include a short controls hint at the bottom.
- Mouse click may select a mode if implemented, but every action must remain keyboard-accessible.

Do not add a separate mode-selection screen. The two menu choices are the mode selector.

---

## 6. Pause overlay

Pause should overlay the current gameplay screen instead of replacing it. Dim the board and side panels so the current state remains recognizable, then draw a centered opaque/semi-opaque panel.

### 6.1 Pause wireframe

```text
                 ┌──────────────────────────────┐
                 │           PAUSED             │
                 │                              │
                 │       > RESUME               │
                 │         RESTART              │
                 │         SOUND: ON            │
                 │         MUSIC: ON            │
                 │         MAIN MENU            │
                 │   M SOUND: ON   N MUSIC: ON  │
                 │     ENTER SELECT  ESC BACK   │
                 └──────────────────────────────┘
```

### 6.2 Pause behavior

- Escape or P opens the pause overlay while playing.
- Resume returns to exactly the same board, active piece, queue, hold state, and statistics.
- Restart starts a new run of the same mode. Because this discards the current run, require one additional confirmation selection (`RESTART? YES / NO`) or make the restart item explicitly confirmable.
- Sound toggles the master sound setting and updates its label immediately.
- Music toggles background music independently of the master sound and updates its label immediately. M and N remain hotkeys for Sound and Music.
- Main Menu abandons the current run and returns to the main menu. Do not save an incomplete Sprint time as a record.
- Up/Down navigates; Enter activates; Escape resumes gameplay.
- The Sprint timer, gravity, lock delay, and other simulation timers remain frozen while paused.
- If the window loses keyboard focus while playing (for example, switching apps), the game pauses automatically so the run cannot continue unseen.

The pause overlay animation may continue, but gameplay simulation must not advance.

---

## 7. Result screens

Use an overlay on top of the final board. Keep the final board visible but dimmed, so the player can see how the run ended.

### 7.1 Marathon game-over overlay

Show:

- `GAME OVER`.
- Final score.
- Level reached.
- Total lines cleared.
- Best score.
- A `NEW RECORD` marker when the run beats the saved record.
- Actions: `RETRY` and `MAIN MENU`.

### 7.2 Sprint success overlay

Show:

- `SPRINT COMPLETE`.
- Completion time as the primary value.
- `40 LINES`.
- Score as a secondary statistic.
- Best time.
- A `NEW RECORD` marker when the run beats the saved best time.
- Actions: `RETRY` and `MAIN MENU`.

### 7.3 Sprint failure overlay

When the player tops out before clearing 40 lines, show:

- `GAME OVER`.
- Lines cleared as `NN / 40`.
- Elapsed time.
- Score.
- Actions: `RETRY` and `MAIN MENU`.

### 7.4 Result interaction

- Retry starts a fresh run in the same mode.
- Main Menu returns to the main menu.
- Up/Down changes selection; Enter activates.
- Escape returns to the main menu.
- Do not let a key held during the final game tick accidentally activate a result-screen item. Require a fresh key press after the result screen appears.
- Show the current `SOUND: ON/OFF` and `MUSIC: ON/OFF` state; `M` and `N` remain available on the result overlay.

---

## 8. Input and interaction design

### 8.1 Gameplay controls

Use the controls defined in `SPECS.md`:

| Action | Default key |
|---|---|
| Move left | Left Arrow / A |
| Move right | Right Arrow / D |
| Soft drop | Down Arrow / S |
| Rotate clockwise | Up Arrow / X |
| Rotate counter-clockwise | Z |
| Hard drop | Space |
| Hold | C / Left Shift |
| Pause / resume | Escape / P |
| Toggle fullscreen | F11 / Alt+Enter |

Do not show the complete controls list over the active board. Show the compact control legend in the left panel and the most important pause/sound hints in the footer.

### 8.2 Menu controls

| Action | Key |
|---|---|
| Previous item | Up Arrow / W |
| Next item | Down Arrow / S |
| Activate | Enter / Space |
| Back / resume | Escape |
| Toggle sound | M |
| Toggle background music | N |
| Quit from main menu | Q |
| Toggle fullscreen (any screen) | F11 / Alt+Enter |

`M` and `N` are available on every screen, including the result overlays, and persist immediately.

### 8.3 Input behavior

- Menu navigation responds to fresh key presses. Holding Up/Down (or W/S) repeats after 350 ms, then every 90 ms; left/right confirmation choices stay fresh-press only.
- Gameplay movement uses the DAS/ARR behavior specified in `SPECS.md`; gameplay edges remain fresh-press only (DAS/ARR is handled by the simulation).
- Menu input and gameplay input must not both consume the same key press during a state transition.
- Clear or rebase input edge/repeat state when entering/leaving pause and result screens so a held key cannot immediately move the new menu or fire a fresh press.
- A click target, if provided, must have a visible hover and pressed state. Do not make essential actions available only by mouse hover.

### 8.4 Focus indication

The currently selected menu action uses:

- A `>` marker or small animated chevron.
- A `panelRaised` background.
- An accent-colored outline.
- High-contrast text.

Do not communicate selection only by changing text color.

---

## 9. Audio and feedback

The initial release should use a small set of short effects. Keep audio optional with a master sound toggle and a separate background-music toggle.

| Event | Feedback |
|---|---|
| Horizontal move | Quiet tick on a fresh press only |
| Soft drop | Soft ticking while descending (throttled) |
| Hold | Short swap blip |
| Rotate | Short, quiet tick |
| Hard drop | Firm impact |
| Piece lock | Soft placement sound |
| Line clear | Bright short chime |
| Four-line clear | Distinct stronger chime |
| T-spin | Distinct short accent (replaces the line-clear cue; also plays for zero-line T-spins) |
| Level increase | Brief ascending cue |
| Game over | Short descending cue |
| Sprint complete | Positive completion cue |
| Background music | Original looping chiptune theme; separate persistent `N` toggle |

Guidelines:

- Do not play a sound for every DAS/ARR movement repeat.
- Avoid overly loud or long sounds.
- Master sound and music mute states persist independently between launches.
- Missing audio assets must not prevent the game from starting.
- The bundled theme (`assets/music/blockfall-theme.wav`) is an original Blockfall composition generated by `packaging/music/make_track.py`; keep its provenance in `assets/ASSETS.md`. A missing or invalid music file falls back silently.

---

## 10. Accessibility and usability

The visual direction is intentionally retro, but usability takes priority over imitation.

- Maintain strong contrast between text, panels, board, and pieces.
- Do not use color as the only indicator of selection, status, or game result.
- Preserve piece shape silhouettes and use a clearly distinct ghost treatment.
- Avoid rapid flashing, large screen shakes, and effects that obscure the board.
- Ensure all core actions and menu actions work with the keyboard.
- Provide visible sound and music on/off states.
- Use concise labels and consistent placement for score, level, lines, and timer.
- Do not make text smaller than the 12–14 px logical range at the base viewport except for decorative details.
- Keep animation cosmetic; no information should be available only through animation or audio.

Configurable key bindings, colorblind palettes, remappable controls, and additional visual effects are possible future enhancements, not release-one requirements.

---

## 11. UI state and implementation guidance

Keep the UI implementation deliberately small. There is no need for a widget toolkit, retained-mode UI framework, scene graph, or separate screen classes.

Recommended responsibilities:

- `renderer.*` composes the board, HUD, menus, and overlays from the current game state and small UI view-state values.
- `ui_draw.*` holds the centralized palette, font loading, text fitting, buttons/cards, and board/preview primitives used by the renderer.
- `input.cpp` samples raylib raw key/mouse state. `input_mapping.*` (blockfall_ui, raylib-free) translates held states into gameplay/UI fresh edges, menu key repeats, and transition rebasing.
- The application controller (`app_controller.*`, raylib-free) owns the menu/pause/result state machine, current menu selection, master sound/music toggles, record updates, focus auto-pause, and transient feedback. The loop feeds it input frames and draws the resulting state.
- `ui_layout.*` holds the shared virtual-coordinate click targets so drawing and hit-testing stay in sync; `ui_state.h` holds the view-state value passed to the renderer.
- `Game` remains responsible for gameplay state and rules only. It must not know about pixel coordinates, fonts, menu focus, or raylib.
- `Persistence` stores master sound, music, and existing local records.

A small collection of drawing helpers is sufficient, for example:

```cpp
void drawPanel(Rectangle bounds, const char* title);
void drawTextCentered(const char* text, Rectangle bounds, int fontSize, Color color);
void drawButton(Rectangle bounds, const char* label, bool selected);
void drawPiecePreview(PieceType type, Rectangle bounds, bool dimmed);
void drawGameplay(const Game& game, const UiLayout& layout);
void drawMainMenu(const UiViewState& ui, const Records& records);
void drawPauseOverlay(const UiViewState& ui);
void drawResultOverlay(const Game& game, const UiViewState& ui, const Records& records);
```

These are illustrative functions, not mandatory interfaces. Prefer a handful of straightforward drawing functions over one class per control.

### 11.1 Rendering order

For gameplay:

1. Window/viewport background.
2. Header and side panels.
3. Board background and grid.
4. Ghost piece.
5. Locked cells.
6. Active piece.
7. Brief gameplay callouts/line-clear effects.
8. Pause or result overlay, when applicable.
9. Footer hints.

### 11.2 UI timing

- Use frame delta time for purely visual transitions and menu animation.
- Use the fixed-step game simulation for gameplay timers and Sprint time.
- Pause must freeze gameplay timing, not merely hide the board.
- Keep animation state outside the deterministic game core unless it affects gameplay rules (it should not).

### 11.3 Performance

- Draw cells and panels using raylib primitives for the initial release.
- Do not introduce a sprite atlas or post-processing pipeline unless profiling identifies a real need.
- Load fonts and audio once; do not load/unload assets during normal screen transitions.
- Cache layout rectangles when the window size changes rather than recalculating complex geometry for every UI element each frame.

---

## 12. UI implementation acceptance criteria

The UI/UX implementation is complete when:

- A player can start Marathon or Sprint from the main menu without navigating a separate mode-selection screen.
- The active board is centered and readable at 960 × 720 and at the minimum supported window size.
- Hold, next-five, ghost, score, level, lines, and mode-relevant timer/record values appear in stable locations.
- Sprint displays progress toward 40 lines and a readable elapsed timer.
- Menus and overlays can be operated entirely with the keyboard.
- Pause freezes all gameplay and Sprint timing while preserving the current run.
- Restart and return-to-menu actions behave as described and do not accidentally trigger from a key held during a transition.
- Marathon, Sprint success, and Sprint failure results show the correct summary and actions.
- Master sound and background music can be toggled independently and both preferences persist.
- Missing font/SFX/music assets have safe fallbacks and do not crash the application.
- Resizing preserves the interface aspect ratio and does not distort the board cells.
- UI animation and audio never affect game logic or simulation timing.
