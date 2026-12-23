# Blockfall — Implementation Plan

## Status
- **State:** Phases 1-6.2 complete; v1 macOS release-ready (Windows/Linux portable/pending smoke). Post-v1 UI/UX, input-mapping, music, and renderer-split polish applied.
- **Target:** macOS-first initial implementation (code kept cross-platform per specs)
- **Source of truth:** [`SPECS.md`](SPECS.md) and [`UI_UX.md`](UI_UX.md)
- **Known gaps:** only platform smoke/ASan-leak limitation remain (see “Known gaps / leftovers”).

This plan turns the specs into an execution order. If a rule/detail conflicts, follow `SPECS.md` / `UI_UX.md` (or update them first).

## Delivery approach (small, reviewable steps)
The project will be built **incrementally in small slices** so each change is easy to review and understand.

Rules for every slice:
- **One coherent slice at a time** (one subsystem or one visible behavior), not a large multi-system dump.
- **Keep it green:** the project builds and existing tests pass at the end of the slice.
- **Core first:** implement/test deterministic game rules before UI/audio/persistence polish.
- **Explain the slice:** after each slice, report what changed, files touched, how to build/run/test, assumptions/tradeoffs, and the suggested next slice.
- **Review checkpoint:** pause after meaningful slices for review before starting the next one (especially before moving to a new phase).
- **No hidden scope creep:** avoid unrelated refactors, extra dependencies, or speculative abstractions.

Suggested slice size:
- ~1 module or 1 behavior + its tests (or 1 UI screen/wiring step).
- Prefer several small PR-sized changes over one “big bang” implementation.

## Locked decisions
- **Assets:** Bundle redistributable font + SFX under `assets/`; document source/license in `assets/ASSETS.md`. Keep safe fallbacks (default font / missing audio must not crash).
- **Music:** SFX plus an original looping chiptune theme (`assets/music/blockfall-theme.wav`) with a separate persistent `N` toggle (added post-v1).
- **Input:** Keyboard support is complete; add **mouse support for UI actions** (main menu, pause/result overlays, sound toggle) with visible hover/pressed/focus states. No mouse gameplay-board interaction.
- **Platform scope:** Build and smoke-test on **macOS first**; keep CMake/code portable for later Windows/Linux validation.
- **Pause restart:** Pause menu `RESTART` uses an in-overlay confirmation: **`RESTART? YES / NO`**.

## Scope (v1)
- Desktop Tetris-style game **Blockfall** (C++17, raylib 6.2, CMake 3.22+).
- Modern rules: 10x20 visible board + 2 hidden rows, 7-bag randomizer (seedable), SRS (JLSTZ + I kick tables), ghost, hold (once per lock), soft/hard drop, lock delay/reset cap, T-spin/combo/back-to-back scoring, level progression.
- Modes: **Marathon** and **Sprint (40 lines)**.
- Retro 960x720 (4:3) virtual UI with letterboxing, keyboard-first + mouse UI support.
- Local persistence: best Marathon score, best Sprint time, sound enabled, music enabled, format version.
- Deterministic core tests (no raylib dependency in core tests).

## Non-goals (v1)
- No multiplayer/networking/cloud saves/accounts.
- No controller support or configurable key bindings.
- No mobile/web build.
- No ECS/scene framework/plugin system/generic engine abstractions.
- No JSON/UI/physics/third-party test framework unless clearly justified.

## Architecture & boundaries
- **`blockfall_core`** (static/lib, no raylib): board, piece data/SRS, randomizer/queue/hold rules, game rules/state/scoring/timers. Deterministic and unit-tested.
- **`blockfall_ui`** (raylib-free): app controller, input mapping (edges/repeats), UI layout/hit targets.
- **`blockfall`** (executable, raylib): window loop, raylib input sampling, renderer + UI draw helpers, audio, persistence, asset loading, main/app wiring.
- **`blockfall_tests`** (executable, no raylib): small dependency-free test harness + core tests.

Rules:
- Game core owns gameplay decisions/timing; renderer/audio are presentation-only.
- Fixed-step simulation at **120 Hz** (`update(fixedDeltaSeconds, input)`); cap large frame deltas.
- No mutable access to core internals; expose read-only accessors needed by UI/tests.
- Keep code small and explicit; prefer data tables + pure functions for geometry/kicks/scoring.

## Target project structure
```text
.
├── CMakeLists.txt
├── CMakePresets.json              # optional
├── README.md
├── PLAN.md
├── AGENTS.md
├── SPECS.md
├── UI_UX.md
├── .gitignore
├── assets/
│   ├── fonts/                     # bundled OFL pixel font
│   ├── music/                     # original looping theme (generated)
│   ├── sounds/                    # bundled CC BY 4.0 SFX
│   └── ASSETS.md                  # source + license for every asset
├── src/
│   ├── main.cpp                   # app loop / screen flow / UI view state
│   ├── game_types.h
│   ├── board.h / board.cpp
│   ├── piece.h / piece.cpp        # geometry, SRS kicks, bag/queue (split only if needed)
│   ├── game.h / game.cpp
│   ├── input.h / input.cpp        # raylib raw key/mouse sampling
│   ├── input_mapping.h / .cpp     # raylib-free gameplay/UI edges + menu repeat
│   ├── ui_draw.h / ui_draw.cpp    # palette, font, text/widget/card helpers
│   ├── renderer.h / renderer.cpp  # screen composition and overlays
│   ├── audio.h / audio.cpp
│   ├── persistence.h / persistence.cpp
└── tests/
    ├── test_main.cpp              # minimal harness/runner
    ├── board_tests.cpp
    ├── piece_tests.cpp
    └── game_tests.cpp
```

## Milestones (broken into reviewable slices)

### Phase 0 — Scaffold and build (macOS-first)
**Goal:** reproducible build + runnable window + test harness.

Slices:
- [x] **0.1 CMake + targets skeleton**
  - Create `CMakeLists.txt` (CMake >= 3.22, C/CXX, C++17, extensions off).
  - Add `blockfall_core`, `blockfall`, `blockfall_tests` targets and warning flags for Blockfall targets only.
  - Add minimal `main.cpp` and minimal test runner that compile.
- [x] **0.2 raylib integration + window smoke**
  - Fetch raylib `6.2` via `FetchContent` (pinned tag), `BUILD_EXAMPLES=OFF`.
  - Open/close a basic raylib window from `blockfall`.
  - Verify `blockfall_tests` links no raylib.
- [x] **0.3 dev ergonomics**
  - Add `.gitignore`, basic `README.md` (build/run/test), `assets/` dirs placeholder, CTest wiring.
  - Add post-build asset copy / deterministic asset-root strategy.
  - **Review checkpoint:** scaffold is small and understandable before game logic starts.

Verification:
- `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug` succeeds.
- `cmake --build build --config Debug` succeeds.
- `ctest --test-dir build --output-on-failure` passes.

### Phase 1 — Deterministic board/piece model
**Goal:** tested core data/rules foundation (no raylib).

Slices:
- [x] **1.1 Core types + board basics**
  - Add `PieceType`, `Rotation`, `Position`, and `Piece`; defer `GameMode`, `GameState`, `InputFrame`, `GameRules`, and `GameStats` to the game/session layer.
  - Implement `Board` storage (10x22) and read-only access.
  - Tests: empty board, bounds/collision basics.
- [x] **1.2 Piece geometry + spawn placement**
  - Implement tetromino orientation data for all 7 pieces (4 states) using spec grid/pivot conventions.
  - Implement placement validation and spawn-position helpers.
  - Tests: 4 unique cells/orientation, rotation cycle, O visual invariance.
- [x] **1.3 Line clear/lock + top-out helpers**
  - Implement lock, full-row detection, compaction, hidden-row checks.
  - Tests: single/double/triple/tetris clears, multi-row compaction, top rows emptied, hidden rows preserved.
- [x] **1.4 SRS data + rotation/kick resolver**
  - Implement SRS kick tables (JLSTZ/I), Y-sign conversion (table Y-up -> board Y-down), rotation candidate resolution.
  - Tests: wall/floor kicks, blocked rotation leaves piece unchanged, I/JLSTZ table separation.
- [x] **1.5 Seven-bag + next queue**
  - Implement deterministic bag randomizer (`std::mt19937`, injectable seed) and 5-piece preview queue.
  - Tests: fixed seed repeatable, each bag contains each piece once, queue maintains >=5 previews.
  - **Review checkpoint:** core model is complete and well-tested before gameplay wiring.

Verification:
- Core tests cover board/piece/randomizer/SRS behavior with no raylib dependency.

### Phase 2 — Playable core loop
**Goal:** end-to-end playable prototype with basic rendering/input.

Slices:
- [x] **2.1 Minimal `Game` state + spawn/game-over**
  - `start/update/restart`, active piece spawn, blocked-spawn top-out, queue/board wiring.
  - Tests: new run reset basics, blocked spawn top-out.
- [x] **2.2 Movement + gravity + fixed timestep**
  - Left/right/soft drop/gravity in fixed 120 Hz updates; cap large frame deltas.
  - Tests: movement/collision, gravity stepping, soft-drop scoring only on successful move.
- [x] **2.3 Lock/hard drop/line clear flow**
  - Hard drop, lock piece, clear lines, spawn next, hidden-row top-out after lock resolution.
  - Tests: hard drop distance/lock, lock writes 4 cells, clear+spawn flow.
- [x] **2.4 Minimal playable raylib front-end**
  - Basic renderer (board grid/cells, active piece, simple HUD text) and keyboard input mapping.
  - Manual smoke test on macOS: play until top-out.
  - **Review checkpoint:** playable but intentionally simple before modern mechanics.

Verification:
- Playable Marathon run until top-out; no invalid board states.
- Gravity/Sprint timing independent of render FPS.

### Phase 3 — Modern mechanics (SRS/hold/ghost/lock delay)
**Goal:** modern-feeling piece control.

Slices:
- [x] **3.1 SRS integration into gameplay**
  - Use full SRS resolver for CW/CCW rotations in `Game` (including O behavior).
  - Tests: gameplay-level rotation/kick cases.
- [x] **3.2 Hold**
  - Hold once-per-lock, swap/empty-slot behavior, spawn-orientation reset, invalid-hold handling per spec.
  - Tests: hold availability/reset, swap correctness, and blocked-hold handling.
- [x] **3.3 Ghost piece**
  - Compute lowest valid position; expose read-only ghost for renderer.
  - Tests: ghost matches hard-drop destination.
- [x] **3.4 DAS/ARR + lock delay/reset cap**
  - Horizontal repeat (150ms/30ms, L/R neutralization), grounded lock delay (500ms), reset on successful move/rotation (max 15), hard-drop immediate lock.
  - Tests: lock delay start/reset/cap; DAS/ARR behavior where practical.
  - **Review checkpoint:** controls feel modern and rules are test-covered.

Verification:
- SRS rotation, hold, ghost, DAS/ARR, and lock-delay rules pass deterministic tests.
- No state corruption on failed actions.

### Phase 4 — Scoring, progression, and modes
**Goal:** rules-complete Marathon and Sprint.

Slices:
- [x] **4.1 Scoring + leveling basics**
  - Line-clear scores, level progression, soft/hard drop points, score multiplier uses pre-clear level.
  - Tests: score/level table cases.
- [x] **4.2 Combo/B2B/T-spin**
  - T-spin mini/full classification (pre-lock board), combo, back-to-back rules.
  - Tests: T-spin cases (including 5th-kick promotion), combo/B2B sequences.
- [x] **4.3 Marathon + Sprint state machine**
  - Mode start/end flows, Sprint timer, 40-line completion (cap display, award full clear score), fail on top-out.
  - Pause/resume/restart transitions (freeze timers).
  - Tests: mode transitions, Sprint completion ordering, pause freeze.
  - **Review checkpoint:** rules complete before visual polish.

Verification:
- Scoring/mode behavior matches `SPECS.md` Section 4/5.
- Sprint completes on reaching 40 lines (no post-win spawn/top-out check).

### Phase 5 — UI/UX, audio, persistence polish
**Goal:** match `UI_UX.md` and make the game feel complete.

Slices:
- [x] **5.1 Layout/viewport foundation**
  - 960x720 virtual viewport, aspect-preserving letterbox, min window ~800x600, centralized layout rectangles/colors.
- [x] **5.2 Gameplay HUD + board presentation**
  - Hold/Next-5/stats panels, ghost styling, board frame/grid, mode-specific stats labels.
- [x] **5.3 Menu + overlays + UI input**
  - Main menu, pause overlay, result overlays; keyboard navigation and mouse hover/click/pressed states for UI actions.
  - Pause restart confirmation (`RESTART? YES / NO`); input-edge reset on transitions.
- [x] **5.4 Audio + assets manifest**
  - Bundle redistributable font + SFX, add `assets/ASSETS.md` with source/license.
  - Audio load/play/mute/fallback/unload; original looping theme with separate persistent `N` toggle added post-v1.
- [x] **5.5 Persistence + final UI polish**
  - Versioned key/value save/load/validate/atomic write in user-data dir.
  - Persist best score/time + sound setting; wire `NEW RECORD` and sound indicator.
  - Tick events are exposed for SFX and UI feedback.
  - **Review checkpoint:** UX complete and safe fallbacks verified.

Verification:
- Keyboard + mouse UI actions work; no accidental held-key activation after transitions.
- Missing/corrupt save or assets do not crash.
- Resize preserves aspect ratio/readability.

### Phase 6 — Quality pass and release readiness (macOS-first)
**Goal:** stable, documented v1.

Slices:
- [x] **6.1 Test and smoke pass (macOS)**
  - Run Debug/Release builds and full tests.
  - Manual smoke checklist: no-save startup, corrupted save, resize/min size, mute/missing assets, pause/resume/restart-confirm, mode flows, clean exit.
  - Verified 2026-12-20: Debug/Release builds and tests pass; macOS smoke checklist passed, including top-out/result and `NEW RECORD` flow.
- [x] **6.2 Cleanup/docs**
  - [x] Verify resource cleanup and save-path behavior (load/unload review, clean-exit logs, overwrite/no-temp/empty-path tests).
  - [x] Run sanitizers where practical (ASan/UBSan): core tests and app smoke pass cleanly; macOS ASan leak reporting is unavailable, so no leak verdict is claimed.
  - [x] Update `README.md` (controls, build/run/test, support status, known limitations) and confirm asset/license docs.
  - [x] Fix renderer font path to match bundled font and remove the unimplemented `R RETRY` hint.
  - Verified 2026-12-20: v1 is release-ready on macOS; Windows/Linux remain portable/pending smoke.

Post-v1 fix:
- [x] **UI polish:** fix main-menu label overflow (wider buttons, shorter copy, fit-to-width button text). Commit `aa5b3a1`.
- [x] **UI/spec leftovers:** Sprint timer hundredths, `SPRINT 40` header, Sprint progress bar, line-clear/T-spin/combo/level-up/lock callouts, and per-run random seed. R key now restarts during gameplay/pause/result.

Verification (exit criteria):
- macOS Debug/Release build and tests pass.
- Manual smoke checklist passes on macOS.
- No known crash/data-loss issues in normal gameplay.
- Windows/Linux marked as portable/pending smoke-test unless validated.

## Suggested implementation order (first slices)
1. **0.1 CMake + targets skeleton** (compile-only, smallest possible).
2. **0.2 raylib window smoke** (confirm dependency/toolchain).
3. **0.3 test harness + README/.gitignore/assets layout**.
4. **1.1 board/types + tests**.
5. **1.2 piece geometry + tests**.
6. Continue phase-by-phase, one slice at a time, with review checkpoints.

## Test plan summary
- **Automated (core, no raylib):** board collision/lock/line-clear/top-out, piece geometry/SRS kicks, 7-bag determinism/queue, hold/lock-delay/reset, scoring/combo/B2B/T-spin, mode transitions, Sprint completion/timer freeze.
- **Manual smoke (macOS first):** startup without save, menu navigation mouse+keyboard, Marathon full run, Sprint success/fail, pause/resume/restart-confirm, resize/letterbox, mute toggle persistence, missing asset fallback, clean exit.

## Reference code (inspiration only)
Local reference: `/Users/qsami/Projects/raylib/tetris-game-with-raylib` (analyzed; no `include/` dir, code is in `src/`).

- **Use as inspiration only (no code copying):** README claims MIT, but no `LICENSE` file is present in that folder.
- **Good patterns to reimplement:** bottom-up row-clear/compaction (Phase 1.3), refillable 7-piece bag concept (Phase 1.5, but deterministic seeded shuffle), and candidate-move/validate/commit-or-reject flow (extend to SRS kick resolution).
- **Avoid carrying over:** raylib-coupled core logic, public mutable board state, `#include "*.cpp"`, polymorphic piece subclasses + `std::map` rotation storage, `rand()` randomness, wall-clock gameplay timing, and missing spec rules (hidden rows, SRS, hold, ghost, lock delay, DAS/ARR, T-spin/combo/B2B, Marathon/Sprint, pause/result flows, tests).

## Risks / watchpoints
- **SRS correctness:** sign convention (Y-up table vs Y-down board) and I-piece/JLSTZ table separation; lock with tests before tuning UI.
- **Timing bugs:** keep simulation fixed-step and independent from rendering; freeze all gameplay timers on pause.
- **Asset licensing:** only bundle assets with clear redistribution terms; record provenance in `assets/ASSETS.md`.
- **Reference-code leakage:** do not copy code/assets from the local tutorial project; reimplement to match Blockfall specs and keep licensing clear.
- **Scope creep:** no editor/networking/settings bloat beyond spec.
- **Cross-platform drift:** avoid macOS-only paths/APIs outside persistence/platform helpers; validate Windows/Linux later.

## Known gaps / leftovers (synced 2026-12-21)
- **Platform validation:** macOS Debug/Release/tests/smoke/ASan+UBSan verified. Windows and Linux remain portable by code/CMake but are not smoke-tested. macOS ASan does not support leak reporting (`detect_leaks` unavailable), so no leak verdict is claimed.
- **Not implemented by design (v1 non-goals):** no controller support, configurable key bindings, online features, or CMake presets.

Resolved in post-v1 polish:
- Sprint timer now uses hundredths (`MM:SS.hh`).
- Gameplay header shows `SPRINT 40`.
- Sprint stats include a compact progress bar.
- Transient UI feedback added for lock flash, line-clear/T-spin/mini/B2B/combo callouts, and level-up indicator; combo indicator shown in stats while active.
- `R` restarts: during gameplay it opens pause restart confirmation (default `YES`, `Enter` confirms), in pause it opens the same confirmation, and on result screens it starts a fresh run.
- New runs/restarts/main-menu resets pick a random seed (`std::random_device`), while explicit-seed tests remain deterministic.
- Post-v1 polish: auto-pause on focus loss, `F11`/`Alt+Enter` fullscreen, T-spin SFX slot, per-cue SFX loudness balancing, version `v1.0.0` in UI/bundles, window/Dock icon for non-bundle runs, `scripts/package-macos.sh` (ad-hoc or Developer ID + notarization), state-aware window title, cursor hiding during play, and UI state machine extracted to raylib-free `app_controller.*` with tests.
- Post-v1 UI/input/audio follow-up: line-clear callouts at 25% / `LEVEL UP` at 40% of board height, vertical menu key repeat with transition rebasing, pure `input_mapping.*` with tests, original looping theme + separate persisted `N` music toggle, and shared palette/widget helpers split into `ui_draw.*`.

## Definition of done (v1)
- [x] Builds with CMake on supported target(s) claimed (macOS verified now).
- [x] Marathon and Sprint playable end-to-end.
- [x] Core mechanics match spec (7-bag, SRS, ghost, hold, drops, lock delay, scoring/T-spin/combo/B2B/level).
- [x] Pause/resume/restart-confirm/game-over/Sprint-complete flows work.
- [x] Retro UI follows `UI_UX.md` essentials; keyboard complete; mouse works for UI actions.
- [x] SFX + music + independent sound/music toggles + local records/settings persist safely.
- [x] Core logic covered by automated tests and runs without raylib.
- [x] Asset/dependency licenses documented; no unnecessary framework/over-engineering.
