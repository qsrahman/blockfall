# Blockfall

Blockfall is a small, polished, single-player falling-block puzzle game (Tetris-style) for desktop.

**Status:** early development (Phases 0–1 core complete; gameplay/UI wiring next). See [`PLAN.md`](PLAN.md) for the incremental build plan.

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

## Current app (temporary smoke window)
- The current build opens a raylib window, draws one smoke frame, and exits. Gameplay and controls arrive in Phase 2.

## Reference
- A local tutorial project (`/Users/qsami/Projects/raylib/tetris-game-with-raylib`) was reviewed for inspiration only. Its README claims MIT but no `LICENSE` file is present there, so Blockfall does not copy its code/assets; relevant ideas are reimplemented to match `SPECS.md`/`UI_UX.md`.

## Assets & licenses
- Bundled third-party assets and licenses are documented in [`assets/ASSETS.md`](assets/ASSETS.md).
- The game code is licensed under the repository [`LICENSE`](LICENSE).
