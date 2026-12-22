# AGENTS.md — Blockfall

Project-specific guidance for coding agents working in this repository.

## Project summary
- **Name:** Blockfall (Tetris-style desktop puzzle game)
- **Stack:** C++17, raylib 6.2, CMake 3.22+
- **Platforms:** macOS-first for initial build/smoke-test; keep code/CMake portable for Windows/Linux.
- **Source of truth:** [`SPECS.md`](SPECS.md) (game rules/architecture) and [`UI_UX.md`](UI_UX.md) (layout/UX). If implementation changes a rule, update the spec first.

## Working style (important)
- **Build in small, reviewable steps.** Do not dump a large multi-system implementation in one go.
- Each step should be a coherent slice (one subsystem/behavior) that keeps the project buildable and tests passing.
- After each slice, report:
  - what changed and why,
  - files touched,
  - how to build/run/test,
  - any assumptions or tradeoffs,
  - suggested next slice.
- Prefer **core logic + tests first**, then wiring/UI/polish.
- Keep changes surgical and easy to review; avoid unrelated refactors.
- When a decision would materially affect gameplay/UI/structure, ask before guessing. Otherwise proceed with explicit assumptions.

## Reference code (inspiration only)
- Local reference analyzed: `/Users/qsami/Projects/raylib/tetris-game-with-raylib` (simple raylib Tetris tutorial project). Its README claims MIT, but no `LICENSE` file is present in that folder — treat as **inspiration only; do not copy code or assets**.
- Useful ideas to adapt (reimplemented to match Blockfall specs):
  - Bottom-up row-clear/compaction pass (clear full rows, then shift remaining rows down) for Phase 1.3.
  - Refillable 7-piece bag concept, but implement as a deterministic seeded `std::mt19937` + `std::shuffle` queue (Phase 1.5), not `rand()`.
  - Candidate move/rotate -> validate -> commit/reject pattern; extend to full SRS kick resolution (Phase 1.4/3.1).
- Do **not** reuse patterns that conflict with this project: raylib-coupled game logic, public mutable board state, `#include "*.cpp"`, polymorphic per-piece subclasses with heap-y rotation maps, `rand()`/wall-clock gameplay timing, missing hidden rows/SRS/hold/ghost/lock delay/scoring modes/tests.

## Architecture boundaries
- **`blockfall_core`**: deterministic game rules/state only. **No raylib dependency.**
- **`blockfall_ui`**: raylib-free app controller/state machine and UI layout/hit-testing; links `blockfall_core`.
- **`blockfall`**: raylib app (window/input/render/audio/persistence/main loop).
- **`blockfall_tests`**: dependency-free tests for core + app logic; links `blockfall_core` and `blockfall_ui` (no raylib).
- **Separation:** game core decides rules/timing/state; renderer/audio are presentation-only and must not affect simulation.
- Simulation uses a **fixed 120 Hz** update step; cap large frame deltas.

## Coding conventions
- C++17, no compiler-specific extensions.
- Prefer simple value types, data tables, and small pure functions over deep class hierarchies.
- Use `enum class`, `std::array`/`std::vector`/`std::optional`/`std::filesystem` as appropriate.
- No raw owning pointers/manual memory management.
- Keep public APIs small; do not expose mutable internal core state.
- Match existing style/formatting (`.clang-format` is present).
- Keep warnings enabled for Blockfall-owned targets; do not force project warning flags onto raylib.

## Gameplay/UX rules to preserve
- Follow `SPECS.md` exactly for board dimensions, SRS/kicks, 7-bag, hold, lock delay/reset cap, scoring/T-spin/combo/B2B/leveling, Marathon/Sprint behavior.
- Follow `UI_UX.md` for 960x720 virtual viewport, letterboxing, layout, overlays, keyboard-first navigation, and mouse support for UI actions.
- Pause freezes gameplay timers; restart from pause requires `RESTART? YES / NO` confirmation.
- Missing assets/save data must fall back safely (no crash).

## Assets & persistence
- Bundle only redistributable assets actually used.
- Record source/license for every third-party asset in `assets/ASSETS.md`.
- v1 audio: **SFX only** (no background music required).
- Save small local settings/records only (versioned key/value file) in the platform user-data directory; write atomically.

## Build / run / test
Use these commands once the project is scaffolded:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build --output-on-failure
```

Run the app from its build output directory so asset paths are deterministic.

## Definition of good progress
- The change is small enough to review.
- Build/tests pass locally for the slice.
- Behavior matches the specs (or the deviation is explicitly called out).
- No unnecessary abstractions, dependencies, or scope creep.
