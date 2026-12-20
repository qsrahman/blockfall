# Blockfall

Blockfall is a small, polished, single-player falling-block puzzle game (Tetris-style) for desktop.

**Status:** early development (Phases 1-3.4 plus the 960x720 viewport foundation are complete; scoring/leveling, modes, menus, audio, and persistence remain). See [`PLAN.md`](PLAN.md) for the incremental build plan.

## Specs
- Gameplay/architecture: [`SPECS.md`](SPECS.md)
- UI/UX: [`UI_UX.md`](UI_UX.md)

## Tech
- C++17
- raylib 6.2 (fetched via CMake `FetchContent`, pinned tag)
- CMake 3.22+

## Build (macOS-first)

Configure and build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
```

Run tests:

```bash
ctest --test-dir build --output-on-failure
```

Run the app (from the build output directory so assets resolve predictably):

```bash
./build/blockfall
```

Notes:
- The first configure may take a while because raylib is downloaded/built by CMake.
- `assets/` is copied next to the built executable as a post-build step.
- `blockfall_core` contains deterministic game logic and is kept free of raylib dependencies; `blockfall_tests` links only `blockfall_core`.

## Current app (minimal playable prototype)
- The app starts a Marathon run immediately on launch.
- Controls: `←`/`A` and `→`/`D` move, `↓`/`S` soft-drops, `Space` hard-drops, `↑`/`X` rotates clockwise, `Z` rotates counter-clockwise, `C`/`Left Shift` holds, `P`/`Esc` pauses, and `R` restarts after top-out.
- Horizontal movement uses DAS/ARR (150 ms / 30 ms). Soft drop replaces gravity while held. Landed pieces use a 500 ms lock delay, reset by successful grounded moves/rotations (max 15 resets). Hard drop locks immediately.
- A translucent ghost shows the landing position; hidden spawn rows are still not drawn.
- The window is resizable: gameplay renders into a fixed 960x720 viewport and is centered with 4:3 letterboxing. HUD includes Hold, a vertical five-piece Next preview, and stats. Menus, scoring/leveling, audio, and persistence remain later work.

## Reference
- A local tutorial project (`/Users/qsami/Projects/raylib/tetris-game-with-raylib`) was reviewed for inspiration only. Its README claims MIT but no `LICENSE` file is present there, so Blockfall does not copy its code/assets; relevant ideas are reimplemented to match `SPECS.md`/`UI_UX.md`.

## Assets & licenses
- Bundled third-party assets and licenses are documented in [`assets/ASSETS.md`](assets/ASSETS.md).
- The game code is licensed under the repository [`LICENSE`](LICENSE).
