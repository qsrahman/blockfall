# Blockfall — Tetris-Style Desktop Game Specification

**Document status:** Initial implementation specification  
**Working title:** Blockfall  
**Target platform:** Desktop (macOS, Windows, Linux)  
**Language:** C++17  
**Graphics and audio:** raylib 6.2  
**Build system:** CMake 3.22+  
**Gameplay target:** Modern Tetris-inspired ruleset  
**Visual direction:** Retro arcade / pixel-art  
**Game modes:** Marathon and Sprint (40 lines)

---

## 1. Project overview

Blockfall is a small, polished, single-player falling-block puzzle game for desktop computers. It uses a modern Tetris-style ruleset and a retro arcade presentation.

The project is intentionally a game, not a reusable game engine. It should have a small codebase, a clear separation between deterministic game rules and raylib-dependent presentation, and enough automated tests to make rotation, collision, scoring, and line-clearing behavior dependable.

### 1.1 Product goals

- Deliver a complete, responsive, keyboard-controlled desktop puzzle game.
- Implement modern core mechanics: seven-bag randomizer, Super Rotation System (SRS), ghost piece, hold, next queue, hard drop, soft drop, lock delay, T-spin recognition, combos, and back-to-back clears.
- Include Marathon and 40-line Sprint modes.
- Provide a cohesive retro arcade look, sound effects, pause/restart flow, and locally saved records.
- Keep the code understandable and straightforward to extend.
- Keep game rules testable without opening a raylib window.

### 1.2 Non-goals

The initial project will not include:

- Multiplayer, online leaderboards, accounts, networking, or cloud saves.
- A level editor, custom piece editor, mod/plugin system, or scripting language.
- Controller support or configurable key bindings in the first release.
- Mobile or web builds.
- A general-purpose entity-component-system architecture or custom rendering engine.
- Multiple visual themes or extensive accessibility settings beyond the basic options listed below.
- Exact compatibility with every historical Tetris game or tournament client. This project uses the explicit rules in this document.

### 1.3 Terminology and branding

The project is a Tetris-style falling-block game. Use original project branding, art, sounds, and UI. Do not copy the Tetris logo, official artwork, music, or other proprietary assets. The working application name is **Blockfall** and can be changed independently of the game rules.

---

## 2. Technical decisions

| Area | Decision |
|---|---|
| Language | C++17 |
| Graphics/window/input/audio | raylib 6.2 |
| Build | CMake 3.22 or newer |
| Dependency acquisition | CMake `FetchContent`, pinned to raylib tag `6.2` |
| Platforms | macOS, Windows, Linux desktop |
| Rendering | 2D drawing with raylib; no external game engine |
| Simulation | Fixed-step update at 120 Hz |
| Board | 10 columns, 20 visible rows, 2 hidden spawn rows |
| Randomizer | Seven-bag, deterministic when supplied a seed |
| Rotation | SRS with separate JLSTZ and I-piece kick tables |
| Testing | CTest and a small dependency-free C++ test harness |
| Persistence | Local files in the platform's user data directory |
| External runtime services | None |

### 2.1 Dependency policy

Use raylib directly through its C API from C++. Do not add the optional `raylib-cpp` wrapper; it is not required to use raylib from C++.

Pin raylib to the `6.2` release tag rather than tracking `master`. Build it as part of the CMake configuration using `FetchContent`, with raylib examples disabled. Do not add a package manager or additional runtime libraries unless a concrete requirement justifies one.

The game itself should not depend on raylib. Only window/input/rendering/audio/presentation code should include `raylib.h`.

### 2.2 Compiler and code standards

- Require C++17.
- Use `std::array`, `std::vector`, `std::deque`, `std::optional`, `std::filesystem`, and standard algorithms where appropriate.
- Prefer value types and simple functions over class hierarchies.
- Use `enum class` for piece types, rotation states, game modes, and game states.
- Avoid raw owning pointers and manual memory management.
- Use `const` and references where they clarify ownership and mutation.
- Enable strong compiler warnings for project-owned code.
- Do not apply project warning flags indiscriminately to raylib's C sources.

---

## 3. Game rules and board model

### 3.1 Playfield

- Board width: **10 cells**.
- Visible board height: **20 rows**.
- Hidden spawn area: **2 rows** above the visible playfield.
- Internal board dimensions: **10 × 22 cells**.
- Internal row `0` is the top hidden row; row `21` is the bottom visible row.
- Coordinates increase to the right and downward.
- A cell is either empty or occupied by a tetromino type.
- The board is fixed-size and stored in a value type, preferably `std::array`.

The renderer does not draw the two hidden rows during normal play. It may draw a subtle top boundary at the first visible row.

### 3.2 Tetrominoes

Implement the seven standard tetromino types:

- I
- O
- T
- J
- L
- S
- Z

Each piece consists of exactly four minos. Each type has four logical rotation states: `Spawn (0)`, `Right (R)`, `Reverse (2)`, and `Left (L)`. The O piece has no visible change when rotated; rotation input may be ignored for O.

Use static, data-driven cell-offset definitions for the four orientations of each piece. Do not create a separate class for each tetromino. Keep geometry and SRS data in one piece-related implementation module.

#### SRS local geometry and pivots

Use these local grids for the spawn (`0`) orientation. Coordinates are zero-based `(x, y)` from the top-left of the local grid. The piece's `x` and `y` position identify the top-left of this local grid on the board. Rotation changes the local cell coordinates but does not change the local-grid origin; SRS kick offsets then translate that origin.

| Piece | Local grid | Spawn cells | Rotation pivot |
|---|---:|---|---|
| J | 3 × 3 | `(0,0), (0,1), (1,1), (2,1)` | `(1,1)` |
| L | 3 × 3 | `(2,0), (0,1), (1,1), (2,1)` | `(1,1)` |
| S | 3 × 3 | `(1,0), (2,0), (0,1), (1,1)` | `(1,1)` |
| T | 3 × 3 | `(1,0), (0,1), (1,1), (2,1)` | `(1,1)` |
| Z | 3 × 3 | `(0,0), (1,0), (1,1), (2,1)` | `(1,1)` |
| I | 4 × 4 | `(0,1), (1,1), (2,1), (3,1)` | `(1.5,1.5)` |
| O | 4 × 4 | `(1,0), (2,0), (1,1), (2,1)` | `(1.5,0.5)` |

Generate successive orientations with a 90-degree clockwise transform around the listed pivot. For a local grid of width `N`, the equivalent integer-cell transform for the JLSTZ and I grids is `x' = N - 1 - y`, `y' = x`. O is visually invariant and may reuse its same cell offsets for every state. Use the same local grid and pivot convention when applying the SRS kick tables below.

For the default 10-column board, use local-grid origin `x = 3` for the centered spawn position and `y = 0` in the two hidden rows. Confirm each spawn placement through the ordinary collision function.

### 3.3 Seven-bag randomizer

- Build a bag containing one instance of each of the seven piece types.
- Shuffle the bag using `std::shuffle` and a `std::mt19937` generator.
- Consume the bag before generating another shuffled bag.
- The next queue must always contain at least five preview pieces while a game is active.
- A seed must be injectable for tests and reproducible game sessions.
- Normal games may seed the generator from a suitable random source.

This prevents long droughts of a piece type and makes automated tests deterministic.

### 3.4 Spawn behavior

- Spawn each new piece in its SRS spawn orientation, horizontally centered in the playfield.
- Spawn coordinates must be selected so the piece appears in the hidden rows and can descend into the visible playfield.
- A newly spawned piece must be collision-checked immediately.
- If the spawn position overlaps an occupied cell or is otherwise invalid, the run ends with a block-out top-out.
- A held piece is respawned in its spawn orientation at the normal spawn location; its previous rotation and position are not retained.

### 3.5 Movement and collision

A piece may move or rotate only when all four resulting minos:

- Are within the board's horizontal boundaries.
- Do not extend below the bottom of the board.
- Do not overlap locked cells.

Cells above the top of the internal board are invalid. Cells in the two hidden rows are valid and may be occupied by an active or locked piece until top-out is evaluated.

Horizontal movement is one cell per successful movement command. A blocked movement does not change the piece state.

### 3.6 Rotation: Super Rotation System (SRS)

Implement SRS with:

- Four rotation states: `0`, `R`, `2`, and `L`.
- Clockwise and counter-clockwise rotation commands.
- The standard JLSTZ kick table for J, L, S, T, and Z.
- The separate standard I-piece kick table.
- No kick search for O; O's displayed shape is unchanged.
- The five kick tests are attempted in order. The first legal candidate is accepted. If none are legal, rotation is rejected.

**Coordinate convention:** SRS kick data is conventionally expressed with positive Y pointing up. The game's board uses positive Y pointing down. When applying a table entry `(dx, dyUp)`, update the board position by `(dx, -dyUp)`. Do not silently reinterpret the table signs.

#### JLSTZ kick tests

Each row lists the five tests in order as `(dx, dyUp)`.

| Transition | Ordered kick tests |
|---|---|
| 0 → R | `(0,0), (-1,0), (-1,1), (0,-2), (-1,-2)` |
| R → 0 | `(0,0), (1,0), (1,-1), (0,2), (1,2)` |
| R → 2 | `(0,0), (1,0), (1,-1), (0,2), (1,2)` |
| 2 → R | `(0,0), (-1,0), (-1,1), (0,-2), (-1,-2)` |
| 2 → L | `(0,0), (1,0), (1,1), (0,-2), (1,-2)` |
| L → 2 | `(0,0), (-1,0), (-1,-1), (0,2), (-1,2)` |
| L → 0 | `(0,0), (-1,0), (-1,-1), (0,2), (-1,2)` |
| 0 → L | `(0,0), (1,0), (1,1), (0,-2), (1,-2)` |

#### I-piece kick tests

Each row lists the five tests in order as `(dx, dyUp)`.

| Transition | Ordered kick tests |
|---|---|
| 0 → R | `(0,0), (-2,0), (1,0), (-2,-1), (1,2)` |
| R → 0 | `(0,0), (2,0), (-1,0), (2,1), (-1,-2)` |
| R → 2 | `(0,0), (-1,0), (2,0), (-1,2), (2,-1)` |
| 2 → R | `(0,0), (1,0), (-2,0), (1,-2), (-2,1)` |
| 2 → L | `(0,0), (2,0), (-1,0), (2,1), (-1,-2)` |
| L → 2 | `(0,0), (-2,0), (1,0), (-2,-1), (1,2)` |
| L → 0 | `(0,0), (1,0), (-2,0), (1,-2), (-2,1)` |
| 0 → L | `(0,0), (-1,0), (2,0), (-1,2), (2,-1)` |

The orientation geometry and pivot convention must be consistent with these tables. Add tests for wall kicks, floor kicks, blocked rotations, and the I-piece-specific kicks.

### 3.7 Ghost piece

- Show a ghost projection of the active piece at the lowest position it can occupy without collision.
- The ghost does not affect collision, scoring, or game state.
- Render it with a dim or translucent version of the piece color, visually distinct from the active piece.
- Recalculate it after movement, rotation, hold, or board changes. It is also acceptable to calculate it on demand during rendering because the board is small.

### 3.8 Hold mechanic

- The player may hold the active piece once per piece lock.
- Pressing hold with an empty hold slot stores the active piece and spawns the next queue piece.
- Pressing hold with an occupied hold slot swaps the active and held types.
- A piece retrieved from hold starts in spawn orientation and at the standard spawn position.
- A hold operation is ignored if the incoming piece cannot spawn; normal top-out behavior applies.
- Hold becomes available again only after the current active piece locks and the next piece is spawned.
- Multiple hold inputs before a lock must not cause multiple swaps.

### 3.9 Drop and lock behavior

- **Soft drop:** while the soft-drop key is held, attempt to move the active piece downward at an accelerated repeat rate. Award 1 point for each cell moved by soft drop.
- **Hard drop:** move the piece to its ghost position, award 2 points per cell descended, then lock it immediately.
- **Gravity:** automatically advances the active piece downward based on the current level's gravity interval. Use the following 60 Hz frame intervals, indexed by level: `48, 43, 38, 33, 28, 23, 18, 13, 8, 6, 5, 4, 3, 2, 1`. Level 15 and above use 1 frame. Convert to seconds by dividing by 60; the fixed-step simulation may accumulate this interval precisely.
- **Soft-drop repeat:** while soft drop is held, attempt one downward cell every 1/60 second, independently of the normal gravity interval. Normal gravity is suspended while soft drop is held so the two sources cannot move the piece in the same update. If a soft-drop attempt cannot move the piece, do not award a point.
- **Grounded state:** a piece is grounded when moving it down one cell would collide.
- **Lock delay:** when first grounded, start a 500 ms lock timer.
- **Lock reset:** a successful horizontal move or rotation while grounded resets the lock timer, up to 15 resets for the current piece. Failed movement/rotation does not reset it.
- When the lock timer expires, or a hard drop occurs, copy the active piece into the board and resolve the lock.
- If a successful move takes the piece off the ground, the lock timer stops. If it becomes grounded again, the timer resumes according to the configured lock-delay policy.
- The initial implementation should use these fixed values; keep them in one `GameRules` configuration structure so they can be tuned later.

### 3.10 Top-out

A run ends when either:

1. A newly spawned piece cannot be placed at its spawn position (block-out), or
2. After a piece locks and line clears are resolved, any locked mino remains in either hidden row.

Do not end a run merely because an active piece temporarily occupies a hidden row while descending.

### 3.11 Line clearing

After locking a piece:

1. Capture any T-spin classification from the active piece and the pre-lock board.
2. Write the piece's four minos into the board.
3. Find every full row in the 22-row board.
4. Remove all full rows in one operation.
5. Shift all rows above the cleared rows downward by the number of rows removed.
6. Fill the newly created top rows with empty cells.
7. Update score, total line count, combo/back-to-back state, and level.
8. Check Sprint completion before spawning another piece. If Sprint has reached 40 lines, transition directly to `Completed`; do not spawn a new piece or perform a spawn top-out check after the run has already been won.
9. Otherwise, check whether any locked mino remains in either hidden row. If so, transition to game over; otherwise spawn the next piece.

Support simultaneous clears of one, two, three, or four lines. No line-clear animation may delay or alter the actual board-state update.

---

## 4. Scoring and progression

Scoring is intentionally specified here so gameplay does not depend on assumptions made during implementation.

### 4.1 Level progression

- Start at level 1.
- Increase the level by one for every 10 total lines cleared.
- `level = 1 + floor(totalLinesCleared / 10)`.
- The score multiplier for a lock uses the level that was active before that lock's line-clear count is applied. Update the displayed level after resolving the clear.

### 4.2 Normal line-clear score

| Clear | Base points |
|---|---:|
| No lines | 0 |
| Single | 100 |
| Double | 300 |
| Triple | 500 |
| Tetris (four lines) | 800 |

Multiply the base by the current level.

### 4.3 T-spin score

A T-spin is considered only when the active piece is a T and its last successful manipulation before locking was a rotation. A subsequent successful horizontal or downward movement cancels the rotation marker. Hard dropping after a rotation preserves the marker.

Use the T piece's pivot and the four diagonal corner cells around it:

- A corner counts as occupied if it contains a locked mino or is outside the board boundary.
- At least three occupied corners are required for a T-spin.
- The two front-facing corners are determined by the T piece's orientation: top for `0`, right for `R`, bottom for `2`, and left for `L`.
- A spin with both front-facing corners occupied is a full T-spin.
- Otherwise, it is a mini T-spin, unless the accepted rotation used the fifth kick test; in that case promote it to a full T-spin.

Use this score table, multiplied by the current level:

| Spin | No lines | Single | Double | Triple |
|---|---:|---:|---:|---:|
| Mini T-spin | 100 | 200 | 400 | Not applicable |
| Full T-spin | 400 | 800 | 1,200 | 1,600 |

The game must classify the spin before the active T piece is written into the locked board. The board corners are checked against the pre-lock board state.

### 4.4 Combo bonus

- A consecutive line-clear chain is a combo.
- The first clear in a chain has combo index 0 and receives no combo bonus.
- Each consecutive clear increments the combo index.
- Award `50 × comboIndex × currentLevel` additional points for a line clear after the first in the chain.
- A lock that clears zero lines resets the combo index to -1 (inactive).

### 4.5 Back-to-back bonus

- A difficult clear is a Tetris or a full T-spin that clears at least one line.
- Consecutive difficult clears form a back-to-back chain.
- Apply a 1.5 multiplier to the line-clear base points for a difficult clear when a back-to-back chain is already active.
- The first difficult clear starts the chain but does not receive the multiplier.
- A normal single, double, or triple clear breaks the chain. A zero-line lock does not break it.
- Mini T-spins do not start or preserve a back-to-back chain in this project ruleset.
- Apply combo points separately; do not multiply combo points by the back-to-back multiplier.

### 4.6 Drop points

- Soft drop: +1 point per cell moved by soft drop.
- Hard drop: +2 points per cell descended.
- Gravity movement gives no points.

### 4.7 Sprint scoring and timer

Sprint uses the same line-clear scoring and level progression as Marathon, but its primary result is elapsed time to 40 lines.

- Start the timer when the run enters the Playing state.
- Stop the timer immediately when the total line count reaches 40.
- If one lock clears more lines than are needed to reach 40, cap the displayed Sprint line count at 40 for completion and still award the score for the full clear.
- Record a best time only for a successful 40-line completion.
- A top-out before 40 lines is a failed Sprint and does not replace the best time.

---

## 5. Game modes and application flow

### 5.1 Marathon

- Objective: survive as long as possible and achieve the highest score.
- No fixed line target or time limit.
- Gravity increases with level.
- Game ends on top-out.
- Save the best Marathon score locally.
- Display score, level, total lines, next queue, and hold piece during play.

### 5.2 Sprint

- Objective: clear 40 lines as quickly as possible.
- Game ends successfully at 40 lines or unsuccessfully on top-out.
- Use the same piece system, SRS, lock delay, scoring, and level progression as Marathon.
- Display elapsed time, line count, score, next queue, and hold piece.
- Save the best completion time locally.

### 5.3 Application/game states

Use a small state enum rather than a separate scene framework:

- `MainMenu`
- `Playing`
- `Paused`
- `GameOver`
- `Completed` (successful Sprint)

The main menu allows the player to select Marathon or Sprint and view the best records. From a finished run, the player can restart the same mode or return to the main menu.

Pause behavior:

- `Escape` or `P` pauses during a run.
- While paused, simulation, gravity, lock delay, and Sprint timer stop.
- Resume returns to the same board and active piece without resetting timing state.
- Restart creates a fresh run using the currently selected mode.

### 5.4 Input mapping

| Action | Default key |
|---|---|
| Move left | Left Arrow or A |
| Move right | Right Arrow or D |
| Soft drop | Down Arrow or S |
| Rotate clockwise | Up Arrow or X |
| Rotate counter-clockwise | Z |
| Hard drop | Space |
| Hold piece | C or Left Shift |
| Pause / resume | Escape or P |
| Confirm / start | Enter |
| Return to menu | Escape from result screen |

Horizontal repeat defaults:

- Move immediately on key press.
- Delayed Auto Shift (DAS): 150 ms.
- Auto Repeat Rate (ARR): 30 ms per additional cell.
- If left and right are held simultaneously, neither direction repeats until only one is held.

These values should be constants in `GameRules`, not scattered throughout input code.

---

## 6. Visual and audio design

### 6.1 Overall art direction

Use a restrained retro arcade aesthetic:

- Dark navy/charcoal background.
- High-contrast tetromino colors.
- Pixel-style font for headings, labels, and score displays.
- Simple rectangular panels, crisp borders, and subtle grid lines.
- Minimal decorative elements; the playfield must remain the visual focus.
- Small flashes or short animations for line clears, level changes, and game completion.

Do not require a CRT shader. Optional scanlines or a subtle glow may be considered after gameplay is complete, but must not reduce readability or frame rate.

### 6.2 Layout

Base design viewport: **960 × 720** (4:3). Preserve this aspect ratio when the desktop window is resized; use a centered virtual viewport with letterboxing and keep the logical board dimensions unchanged. The minimum window size is approximately **800 × 600**. See [`UI_UX.md`](UI_UX.md) for exact layout bounds.

Suggested layout:

- Center: 10 × 20 visible playfield with clear cell borders.
- Left panel: hold piece and mode information.
- Right panel: next five pieces, score, level, lines, timer, and best record.
- Main menu: game title, Marathon and Sprint choices, controls hint, and local records.
- Paused/result states: clear centered overlay with the available actions.

The board and side panels should be positioned from a small layout calculation rather than hardcoded independently throughout the renderer.

### 6.3 Tetromino presentation

- Give each tetromino a stable, distinct color.
- Draw a dark cell border or inset highlight to create a classic arcade block appearance.
- Active piece must be visually stronger than the ghost piece.
- Ghost piece must remain identifiable on every board background.
- Locked cells remain static except during line-clear feedback.

### 6.4 Assets

Bundle only assets that are actually used:

- One pixel/arcade font with a license compatible with redistribution.
- A small set of short sound effects: rotate, horizontal move, soft drop, hard drop, hold, lock, line clear, Tetris clear, level up, and game over/completion.
- An original short looping background track (`assets/music/blockfall-theme.wav`), generated by `packaging/music/make_track.py`. Keep the track original or clearly licensed and record its provenance in `assets/ASSETS.md`.

Record the origin and license of every third-party asset in `assets/ASSETS.md`. Do not commit assets with unclear redistribution rights. The game must still start with graceful fallbacks if a non-essential audio file or font fails to load.

### 6.5 Audio behavior

- Include a master sound toggle or mute control.
- If background music is bundled, give it a separate music toggle independent of the master sound setting.
- Avoid playing a sound on every repeated horizontal movement if that becomes noisy.
- Update a looping music stream regularly while loaded; stop, unload, and release all raylib audio resources before closing the audio device.
- Audio is presentation only and must never control simulation timing.

### 6.6 UI/UX design

The detailed UI/UX specification is maintained in [`UI_UX.md`](UI_UX.md). It defines the 960 × 720 retro arcade layout, palette and typography, gameplay HUD, main menu, pause overlay, Marathon/Sprint result overlays, keyboard navigation, resizing behavior, accessibility guidance, and UI acceptance criteria.

Key decisions:

- Use a 960 × 720 (4:3) virtual design viewport and preserve its aspect ratio when resizing.
- Keep the playfield centered at 280 × 560 logical pixels (10 × 20 cells at 28 px per cell).
- Put Hold and concise controls on the left; show the next five pieces and mode-specific statistics on the right.
- Start Marathon or Sprint directly from the main menu; do not add a separate mode-selection screen.
- Draw pause and result screens as overlays so the final/current board remains visible.
- Support complete keyboard navigation. Mouse interaction is optional and must not be required.
- Keep UI state and raylib drawing outside the deterministic game core. Use simple drawing functions, not a widget framework.

---

## 7. Persistence

Persist only small local records and settings. No database is required.

### 7.1 Stored values

- Best Marathon score.
- Best Sprint completion time (milliseconds).
- Sound enabled/disabled.
- Music enabled/disabled (independent of master sound).
- Data format version.

### 7.2 Storage location

Store data in the conventional per-user application data directory:

- macOS: `~/Library/Application Support/Blockfall/`
- Windows: `%APPDATA%/Blockfall/`
- Linux: `$XDG_DATA_HOME/blockfall/`, falling back to `~/.local/share/blockfall/`.

Do not store mutable high scores beside the executable or inside the source/assets directory.

### 7.3 File format and safety

Use a simple versioned text format (key/value lines) to avoid adding a JSON dependency. Example:

```ini
version=1
marathon_best_score=12345
sprint_best_time_ms=98765
sound_enabled=true
music_enabled=true
```

Validate values when loading. If the file is missing or malformed, fall back to safe defaults and continue. Write to a temporary file first, then replace the previous save file to reduce the chance of corrupting records if the application exits during a save.

---

## 8. Architecture

### 8.1 Architectural principle

Use a small, explicit separation:

1. **Game core:** board, pieces, rules, scoring, timers, and run state. No raylib dependency.
2. **Platform/presentation:** raylib window, keyboard input, drawing, and audio.
3. **Persistence:** read/write the small local record/settings file.

Do not introduce an ECS, entity hierarchy, dependency injection container, generic event bus, plugin system, or an abstract rendering backend. There is one game, one window, and one renderer.

### 8.2 Runtime flow

```text
main()
  ├── initialize raylib window and audio
  ├── load assets and local records
  ├── create Game
  └── main loop
       ├── read keyboard state -> InputFrame
       ├── accumulate frame time
       ├── run Game::update() at fixed 120 Hz steps
       ├── react to simple GameEvents (sound/save/result)
       └── Renderer::draw(game snapshot/state)
  ├── save records/settings if changed
  ├── unload assets and audio
  └── close raylib window
```

Use a fixed-step simulation accumulator. Cap unusually large frame deltas (for example, after a debugger pause) to avoid a burst of excessive simulation updates. Rendering runs once per display frame and does not determine gravity or Sprint timing.

### 8.3 Core types

Suggested types:

```cpp
enum class PieceType { I, O, T, J, L, S, Z };
enum class Rotation { Spawn, Right, Reverse, Left };
enum class GameMode { Marathon, Sprint };
enum class GameState { MainMenu, Playing, Paused, GameOver, Completed };

struct Position { int x; int y; };
struct Piece { PieceType type; Rotation rotation; Position origin; };
struct InputFrame { /* held and just-pressed actions */ };
struct GameRules { /* gravity, DAS, ARR, lock delay, reset limit */ };
struct GameStats { int score; int lines; int level; int combo; bool backToBack; };
```

These are starting points, not a requirement to reproduce the exact code. Keep structures simple and avoid turning every value into a class.

### 8.4 Main responsibilities

#### `Board`

- Own the 10 × 22 cell array.
- Answer whether a piece placement is valid.
- Lock a piece into the board.
- Find and clear full rows.
- Expose read-only cell access for rendering and tests.
- Avoid drawing or reading keyboard state.

#### `Piece` / piece data and randomizer

- Store tetromino type, rotation, and board position.
- Provide orientation cell offsets.
- Apply SRS rotation candidates and kick tests.
- Provide a seven-bag randomizer and next-piece queue.
- Keep the hold slot and hold-availability rule with the game/piece system; do not make a separate class for every tetromino.

#### `Game`

- Own the current board, active piece, queue, hold piece, game mode, game state, timers, and statistics.
- Process `InputFrame` commands.
- Apply gravity, soft drop, hard drop, lock delay, line clears, top-out, and progression.
- Produce a small set of simple events for presentation, such as `PieceLocked`, `LineCleared`, `TetrisCleared`, `LevelChanged`, `GameOver`, and `SprintCompleted`.
- Expose read-only state needed by the renderer.
- Contain no raylib types or calls.

#### `Input`

- Translate raylib keyboard state into `InputFrame`.
- Track key-press edges and held states.
- Keep platform key constants out of the game core.
- Do not implement game rules or collision behavior.

#### `Renderer`

- Draw menu, playfield, active piece, ghost, hold, next queue, statistics, pause overlay, and result screens.
- Load and own visual assets, or receive them through a small resource structure.
- Keep drawing code out of `Game` and `Board`.
- Use raylib drawing primitives; sprite atlases are not necessary for the first version.

#### `Audio`

- Load, play, and unload short sound effects.
- React to game events from the main loop.
- Never affect game state or simulation timing.

#### `Persistence`

- Resolve the per-user save directory.
- Load and validate records/settings.
- Save updated values safely.
- Have no dependency on gameplay or rendering.

### 8.5 Game core API shape

A practical public surface for the game class is sufficient:

```cpp
class Game {
public:
    explicit Game(GameRules rules = {}, unsigned int seed = /* generated seed */);

    void start(GameMode mode);
    void update(double fixedDeltaSeconds, const InputFrame& input);
    void pause();
    void resume();
    void restart();

    GameState state() const;
    GameMode mode() const;
    const Board& board() const;
    const Piece& activePiece() const;
    const GameStats& stats() const;
    // Read-only queue/hold/timer/event accessors as needed.
};
```

Do not expose mutable references to internal board or piece state. Add only accessors that the renderer, UI, or tests actually need.

---

## 9. Suggested project structure

Keep the source tree shallow. Do not create a directory for every type or a separate library for every subsystem.

```text
blockfall/
├── CMakeLists.txt
├── CMakePresets.json              # Optional; useful for repeatable local builds
├── README.md
├── SPECS.md
├── UI_UX.md
├── .gitignore
├── assets/
│   ├── fonts/
│   │   └── arcade-font.ttf
│   ├── music/
│   │   └── blockfall-theme.wav
│   ├── sounds/
│   │   ├── rotate.wav
│   │   ├── lock.wav
│   │   ├── line-clear.wav
│   │   ├── tetris-clear.wav
│   │   └── game-over.wav
│   └── ASSETS.md
├── src/
│   ├── main.cpp
│   ├── game_types.h
│   ├── board.h
│   ├── board.cpp
│   ├── piece.h
│   ├── piece.cpp
│   ├── game.h
│   ├── game.cpp
│   ├── input.h
│   ├── input.cpp
│   ├── input_mapping.h
│   ├── input_mapping.cpp
│   ├── renderer.h
│   ├── renderer.cpp
│   ├── ui_draw.h
│   ├── ui_draw.cpp
│   ├── audio.h
│   ├── audio.cpp
│   ├── persistence.h
│   └── persistence.cpp
└── tests/
    ├── test_main.cpp
    ├── board_tests.cpp
    ├── piece_tests.cpp
    └── game_tests.cpp
```

### 9.1 Structure notes

- `game_types.h` contains small shared enums and value types; it must not become a miscellaneous utility dump.
- `board.*` owns grid operations.
- `piece.*` owns tetromino orientation data, SRS kick tables, seven-bag randomization, and queue/hold-related piece data if this remains cohesive. If queue logic makes the file unwieldy, split only that logic into `piece_queue.*`.
- `game.*` coordinates gameplay and scoring. It should not be split into separate manager classes unless the implementation becomes genuinely difficult to navigate.
- `input.cpp`, `renderer.*`, `ui_draw.*`, and `audio.*` are the only modules that need raylib directly. `input.cpp` samples raw keys/mouse; `ui_draw.*` provides the palette, font, text/widget helpers, and mode/record cards.
- `app_controller.*` owns the deterministic menu/pause/result state machine and tick-to-cue mapping; `input_mapping.*` turns `RawInput` into gameplay/UI edges plus menu key repeats; `ui_layout.*` owns shared virtual-coordinate click targets; `ui_state.h` holds the view state. None of these depend on raylib.
- `renderer.*` composes game-specific screens and overlays from the shared drawing helpers.
- `persistence.*` uses the C++ standard library and platform environment variables.
- Tests compile the game core, app controller, input mapping, and UI layout without linking raylib.
- Keep generated files and downloaded dependencies in the build directory, not in `src/`.

### 9.2 Build targets

Use four principal targets:

- `blockfall_core`: board, piece, and game logic; no raylib dependency.
- `blockfall_ui`: raylib-free app controller, input mapping, UI layout/hit-testing, and view state; links `blockfall_core`.
- `blockfall`: executable; links `blockfall_ui` and raylib, and includes input, renderer, UI drawing helpers, audio, persistence, and `main.cpp`.
- `blockfall_tests`: test executable; links `blockfall_core` and `blockfall_ui` (no raylib).

This is a useful test boundary, not a reason to create a large multi-library architecture.

---

## 10. Build and run requirements

### 10.1 CMake configuration

- Minimum CMake version: 3.22, matching the current raylib 6.2 project requirement.
- Enable C and CXX because raylib is compiled as C while the game is C++.
- Set C++17 as required; disable compiler-specific language extensions.
- Fetch raylib from `https://github.com/raysan5/raylib.git` at tag `6.2`.
- Set `BUILD_EXAMPLES=OFF` before making raylib available.
- Link the executable to the raylib target supplied by the dependency.
- Keep compiler warning flags scoped to Blockfall targets.
- Copy the `assets/` directory beside the built executable as a post-build step, or otherwise establish one predictable asset root.

### 10.2 Expected developer commands

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build --output-on-failure
```

Run the application from its build output directory so its asset path is deterministic. Document any platform-specific prerequisites discovered during implementation.

### 10.3 Platform expectations

- macOS: support Apple Silicon and Intel where supported by the selected compiler/toolchain and raylib build.
- Windows: support a current 64-bit Visual Studio or MinGW-w64 toolchain.
- Linux: support common X11/Wayland desktop environments with the required system development packages for the selected raylib backend.

Do not claim a platform is supported until it has been built and smoke-tested on that platform.

---

## 11. Testing strategy

Game logic must be deterministic and testable without raylib.

### 11.1 Board tests

- Empty board accepts a valid spawn placement.
- Horizontal wall collisions are rejected.
- Floor collision is rejected.
- Locked-cell overlap is rejected.
- Locking writes exactly four cells.
- Single, double, triple, and four-line clears remove the correct rows.
- Multiple simultaneous full rows are compacted correctly.
- Cleared top rows become empty.
- Hidden rows are preserved and top-out is detected after lock resolution.

### 11.2 Piece and randomizer tests

- Each tetromino orientation contains exactly four unique cells.
- Rotation cycles through the four states.
- O rotation does not change its visible geometry.
- JLSTZ and I pieces use their correct, separate kick tables.
- Wall and floor kick cases work in both directions.
- A fully blocked rotation is rejected without mutating the piece.
- A fixed random seed produces a repeatable bag sequence.
- Every complete bag contains each tetromino exactly once.
- Queue replenishment maintains the required preview count.

### 11.3 Game tests

- New runs reset board, queue, hold, timers, combo, back-to-back, score, and line count.
- Hold is usable once per piece and is re-enabled after lock.
- Hard drop reaches the lowest legal position and locks immediately.
- Soft drop scores only for cells actually moved.
- Gravity interval changes at the configured level boundaries.
- Lock delay starts when grounded and resets only after successful eligible actions.
- Lock reset cap is enforced.
- Top-out occurs on blocked spawn and hidden-row lock conditions.
- Score tables, combo bonus, back-to-back bonus, and drop points match this document.
- T-spin mini/full classification covers corner occupancy, orientation, and fifth-kick promotion.
- Marathon ends only on top-out.
- Sprint completes at 40 lines and records elapsed time only on success.
- Pause freezes gravity, lock delay, and Sprint timer.

### 11.4 UI controller and layout tests

- Main-menu navigation, mouse selection, mode start, and quit.
- Pause resume, restart confirmation (YES/NO), master sound toggle, separate music toggle, and return to main menu.
- Result record updates, retry, and return to menu for Marathon and Sprint.
- Focus-loss auto-pause and pending-input clearing.
- Playing input merge, pause edge handling, and fixed-step edge clearing/feedback.
- Tick-to-SFX cue mapping (including hard-drop lock suppression and T-spin/Tetris cue replacement).
- Rename/alias key mapping, fresh-press edges, Alt+Enter fullscreen, menu key-repeat timing, and rebasing held keys across screen transitions.
- Shared virtual-coordinate hit targets.

### 11.5 Manual smoke tests

- App starts with no save file.
- Main menu can start both modes.
- All controls work and do not repeat unexpectedly; holding Up/Down repeats menu navigation after a modest delay.
- Window close exits cleanly.
- Master mute and the separate music toggle work and persist; missing sound/music assets do not crash the game.
- Records survive a restart of the application.
- Save file corruption falls back to defaults.
- App works at the initial window size on each supported desktop platform.

---

## 12. Phased implementation plan

Each phase should leave the project building and in a testable state. Do not start visual polish before the game core is correct.

### Phase 0 — Repository and build scaffold

**Goal:** Establish a minimal, reproducible C++/raylib project.

Tasks:

1. Create the CMake project and pin raylib 6.2 through `FetchContent`.
2. Configure C and C++ languages, C++17, warning flags, and Debug/Release builds.
3. Create `blockfall_core`, `blockfall`, and `blockfall_tests` targets.
4. Add a minimal raylib window that opens and closes.
5. Add a dependency-free test harness and one passing smoke test.
6. Add `.gitignore`, `README.md`, and the initial assets directory.

**Acceptance criteria:**

- A clean configure/build works from an empty build directory.
- The executable opens a window on the development platform.
- CTest runs successfully.
- Core tests do not link raylib.

### Phase 1 — Board and tetromino data

**Goal:** Implement and test the basic deterministic model.

Tasks:

1. Define game enums, positions, piece data, and board cell values.
2. Implement the 10 × 22 board.
3. Define all seven tetrominoes and their four orientation states.
4. Implement collision/placement validation.
5. Implement locking and full-row detection/compaction.
6. Add deterministic seven-bag randomization and a five-piece preview queue.
7. Add unit tests for board, geometry, bag distribution, and line clearing.

**Acceptance criteria:**

- All board and piece tests pass.
- A fixed seed creates a repeatable sequence.
- No raylib code is required by this phase's tests.

### Phase 2 — Playable core loop

**Goal:** Make a complete but visually basic playable game.

Tasks:

1. Implement active-piece spawning and top-out checks.
2. Implement left/right movement and basic rotation.
3. Implement gravity and fixed-step simulation.
4. Implement soft drop and hard drop.
5. Lock pieces, clear lines, spawn the next piece, and detect game over.
6. Add a simple raylib renderer for the board, active piece, and score.
7. Add keyboard input mapping.

**Acceptance criteria:**

- The player can play continuously until top-out.
- Board state remains valid through repeated movement, drops, and line clears.
- Simulation speed is independent of rendering frame rate.

### Phase 3 — Modern movement and piece management

**Goal:** Implement the modern core mechanics.

Tasks:

1. Replace basic rotation with complete SRS geometry and kick tables.
2. Add dedicated tests for I and JLSTZ kicks.
3. Implement hold and hold availability per piece.
4. Implement the ghost projection.
5. Implement DAS/ARR horizontal repeat.
6. Implement 500 ms lock delay and the 15-reset cap.
7. Verify spawn behavior, hidden rows, and top-out edge cases.

**Acceptance criteria:**

- SRS behavior matches the tables in this specification.
- Hold, ghost, and lock delay work without corrupting board state.
- All relevant logic is covered by deterministic tests.

### Phase 4 — Scoring and the two game modes

**Goal:** Complete the ruleset and progression.

Tasks:

1. Implement score and level progression.
2. Implement drop points, combo bonuses, and back-to-back logic.
3. Implement T-spin mini/full detection and scoring.
4. Add Marathon mode and its game-over flow.
5. Add Sprint mode, elapsed-time measurement, 40-line completion, and failed-run handling.
6. Add pause/resume/restart transitions.
7. Add comprehensive scoring and game-mode tests.

**Acceptance criteria:**

- All scoring cases match Section 4.
- Marathon and Sprint have distinct, correct end conditions.
- Pause freezes every simulation timer.
- Sprint completion is triggered at 40 lines, not after another piece spawns.

### Phase 5 — Retro presentation, UI/UX, audio, and persistence

**Goal:** Turn the functional prototype into a cohesive desktop game that follows `UI_UX.md`.

Tasks:

1. Implement the 960 × 720 virtual viewport and aspect-preserving resize behavior.
2. Implement the main menu with direct Marathon/Sprint selection and visible local records.
3. Implement the centered board layout, Hold panel, next-five queue, statistics, and controls hints.
4. Apply the retro palette, typography, panel treatment, and tetromino colors from `UI_UX.md`.
5. Add keyboard navigation and visible selection/focus states for menus and overlays.
6. Add pause, Marathon game-over, Sprint success, and Sprint failure overlays.
7. Add short sound effects and a persistent master sound toggle.
8. Implement platform-specific user data directory resolution.
9. Persist Marathon best score, Sprint best time, and settings.
10. Add small line-clear, level-up, and state-transition animations without changing simulation rules.

**Acceptance criteria:**

- The game is fully navigable with a keyboard.
- Missing optional assets do not prevent startup.
- Records persist across application launches.
- The visual style is consistent and the playfield remains readable.

### Phase 6 — Quality, packaging, and release readiness

**Goal:** Prepare reliable desktop builds.

Tasks:

1. Test Debug and Release configurations.
2. Test on macOS, Windows, and Linux; fix platform-specific build and asset-path issues.
3. Check resource cleanup and save-file error handling.
4. Run tests and sanitizers where available.
5. Verify window close, pause, restart, and application shutdown paths.
6. Create platform-appropriate release packaging or archives.
7. Document controls, build commands, dependency licensing, asset licensing, and known limitations.

**Acceptance criteria:**

- Clean builds succeed on each platform claimed as supported.
- No known crash or data-loss issues remain in normal gameplay.
- All automated tests pass.
- Release package contains the executable and required assets/licenses.

---

## 13. Definition of done

The initial release is complete when:

- The game builds with CMake on the supported desktop platforms.
- Marathon and Sprint both work end-to-end.
- Seven-bag randomization, SRS rotation, ghost piece, hold, hard/soft drop, gravity, and lock delay work correctly.
- T-spin, combo, back-to-back, level, and score behavior matches the defined rules.
- Pause, resume, restart, game-over, and Sprint-complete flows work.
- Retro presentation, sound effects, and local records are included.
- The core game logic is covered by automated tests and does not require raylib to test.
- Asset and dependency licenses are documented.
- No unnecessary engine framework or over-modularized architecture has been introduced.

---

## 14. Implementation guardrails

These rules should be followed throughout development:

1. Build the smallest complete implementation that satisfies this document.
2. Keep gameplay rules independent of raylib.
3. Use one `Game` coordinator, one `Board`, and one cohesive piece-data/randomizer module; add types only when they simplify real code.
4. Do not add ECS, a scene framework, service locator, dependency injection, generic event bus, or plugin architecture.
5. Do not introduce a third-party JSON library, UI toolkit, physics engine, or testing framework without a clear need.
6. Prefer data tables and small pure functions for tetromino geometry, kicks, collision, scoring, and line clearing.
7. Keep simulation updates deterministic and fixed-step.
8. Test rule changes at the game-core level before adjusting the renderer.
9. Keep rendering and audio cosmetic; they must not make gameplay decisions.
10. Do not silently change rules, scoring, dimensions, timing constants, or controls. Update this specification first when a deliberate rules change is required.
11. Keep functions focused, but do not split code into files merely to make every function or struct its own module.
12. Preserve a working build at the end of every implementation phase.

---

## 15. References

- raylib project: <https://github.com/raysan5/raylib>
- raylib 6.2 release notes: <https://github.com/raysan5/raylib/discussions/6276>
- raylib CMake options: <https://github.com/raysan5/raylib/blob/6.2/CMakeOptions.txt>
- raylib 6.2 cheatsheet: <https://www.raylib.com/cheatsheet/cheatsheet_v6.2.pdf>
- raylib official examples: <https://www.raylib.com/examples.html>

The SRS kick data and the explicit game rules above are part of this project's specification. Implement them as written rather than depending on an external gameplay library.
