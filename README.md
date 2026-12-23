# Blockfall

Blockfall is a small, polished, single-player falling-block puzzle game (Tetris-style) for desktop.

**Status:** v1 is complete and release-ready on macOS. Windows/Linux code is portable but pending smoke tests. See [`PLAN.md`](PLAN.md) for the incremental build plan.

## Specs
- Gameplay/architecture: [`SPECS.md`](SPECS.md)
- UI/UX: [`UI_UX.md`](UI_UX.md)

## Tech
- C++17
- raylib 6.2 (fetched via CMake `FetchContent`, pinned tag)
- CMake 3.22+
- Fixed 120 Hz simulation; rendering and audio are presentation-only

## Build and test

Debug:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build --output-on-failure
```

Release:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release --config Release
ctest --test-dir build-release --output-on-failure
```

On macOS the build produces `build-release/Blockfall.app`:

```bash
open build-release/Blockfall.app
```

Elsewhere, run the executable from its build output directory so asset paths resolve:

```bash
cd build
./blockfall
```

Notes:
- The first configure may take a while because raylib is downloaded/built by CMake.
- On macOS, `assets/` and the app icon are copied into `Blockfall.app/Contents/Resources`, and the bundle is ad-hoc signed after each build. Assets are copied next to the executable on other platforms.
- `blockfall_core` contains deterministic game logic and is kept free of raylib dependencies. `blockfall_ui` contains the raylib-free menu/pause/result controller, input mapping, and UI layout; `blockfall_tests` links those two libraries without raylib.

## Package a self-contained macOS app

Run the packaging script (Apple Silicon only — builds Release, signs, and zips):

```bash
scripts/package-macos.sh
```

It requires macOS and produces `dist/Blockfall-<version>-macos.zip` containing `Blockfall.app` with the font, SFX, music, and icon inside the bundle. The app runs from any directory (including Finder) and keeps saves in `~/Library/Application Support/Blockfall/`. Use `--build-dir` / `--out-dir` to change locations; `scripts/package-macos.sh --help` lists all options.

By default the app is ad-hoc signed. For distribution without Gatekeeper friction, sign with a Developer ID and notarize:

```bash
# One-time: store notary credentials in the login keychain.
xcrun notarytool store-credentials blockfall-notary \
  --apple-id you@example.com --team-id TEAMID --password <app-specific-password>

scripts/package-macos.sh \
  --sign "Developer ID Application: Your Name (TEAMID)" \
  --notarize blockfall-notary
```

`--sign` re-signs the bundle with hardened runtime and a secure timestamp; `--notarize` submits the zip to Apple, waits, staples the ticket, and re-zips. The env vars `BLOCKFALL_SIGN_IDENTITY` and `BLOCKFALL_NOTARY_PROFILE` provide the same options.

Notes:
- CMake defaults macOS builds to `CMAKE_OSX_ARCHITECTURES=arm64`; the app runs on Apple Silicon Macs only (not Intel).
- Without notarization, recipients may need to right-click → **Open** the first time, or run `xattr -dr com.apple.quarantine Blockfall.app` on a downloaded copy.
- The minimum supported version is macOS 11.0 (`CMAKE_OSX_DEPLOYMENT_TARGET`).
- The app icon is generated from the game's own Pixel Gem palette: `python3 packaging/macos/make_icon.py` (requires Pillow and `iconutil`).

## Play

The app opens on a main menu with **Marathon** (endless) and **Sprint** (40 lines).

Keyboard:

| Context | Controls |
|---|---|
| Main menu | `Up`/`Down` or `W`/`S` select (hold to repeat), `Enter`/`Space` start, `M` sound, `N` music, `Esc`/`Q` quit |
| Gameplay | `Left`/`A` and `Right`/`D` move, `Down`/`S` soft drop, `Space` hard drop, `Up`/`X` rotate CW, `Z` rotate CCW, `C`/`Left Shift` hold, `P`/`Esc` pause, `R` restart, `M` sound, `N` music |
| Pause | `Up`/`Down` select, `Enter`/`Space` confirm, `Esc` back/resume, `R` restart confirm; restart asks `YES`/`NO` (default `NO`), `M` sound, `N` music |
| Result | `Up`/`Down` choose `RETRY` or `MAIN MENU`, `Enter`/`Space` confirm, `R` retry, `Esc` main menu, `M` sound, `N` music |

Mouse clicks work for menu, pause, and result buttons. There is no mouse interaction with the playfield.

`F11` or `Alt+Enter` toggles fullscreen on any screen. During play, the game auto-pauses if the window loses focus, hides the pointer cursor, and updates the window title with the current mode/state. On macOS, the standard app menu provides About and Quit (`Cmd+Q`).

## Features

- 10×20 visible board with two hidden spawn rows, 7-bag randomizer, SRS kicks, ghost piece, and hold once per lock.
- Soft drop, hard drop, DAS/ARR horizontal repeat (150 ms / 30 ms), and 500 ms grounded lock delay with a 15-reset cap.
- Line-clear, T-spin, combo, back-to-back, and level scoring; Marathon and Sprint modes.
- 960×720 virtual viewport with 4:3 letterboxing; resizable down to an 800×600 content area.
- Audio: bundled CC BY 4.0 arcade SFX pack (Vircon32) plus an original looping chiptune theme generated by `packaging/music/make_track.py`; `M` toggles master sound and `N` toggles background music independently. Both settings persist.
- Vertical menu navigation repeats while held after a 350 ms delay (90 ms interval) and rebases across screen transitions.
- Local records/settings in the platform user-data directory:
  - macOS: `~/Library/Application Support/Blockfall/save.cfg`
  - Windows: `%APPDATA%/Blockfall/save.cfg`
  - Linux: `$XDG_DATA_HOME/blockfall/save.cfg` or `~/.local/share/blockfall/save.cfg`

## Support status and known limitations

- macOS Debug/Release builds, tests, a GUI smoke pass, and an ASan/UBSan run are verified. macOS ASan does not report leaks, so no leak verdict is claimed.
- Windows/Linux code is kept portable but has not been smoke-tested yet.
- No controller support or configurable key bindings in v1.
- Sprint 40-line completion is covered by deterministic core tests; the GUI smoke pass did not play a full Sprint to completion.
- Missing font/SFX/music files fall back safely to the raylib default font and silent audio. A missing or corrupt save falls back to defaults.

## Reference

A local tutorial project (`/Users/qsami/Projects/raylib/tetris-game-with-raylib`) was reviewed for inspiration only. Its README claims MIT but no `LICENSE` file is present there, so Blockfall does not copy its code/assets; relevant ideas are reimplemented to match `SPECS.md`/`UI_UX.md`.

## Assets and licenses

- Bundled font/SFX/music assets and licenses are documented in [`assets/ASSETS.md`](assets/ASSETS.md) (Press Start 2P under SIL OFL 1.1; "Retro game sound effects" by Vircon32 under CC BY 4.0; original "Blockfall Theme" generated by `packaging/music/make_track.py`).
- The game code is licensed under the repository [`LICENSE`](LICENSE).
