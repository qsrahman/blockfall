# Assets

Only redistributable assets used by Blockfall are stored in this directory.
Every third-party asset must have a clear source and license.

## Font

| File | Source | Author | Source URL | License | Notes |
|---|---|---|---|---|---|
| `fonts/PressStart2P-Regular.ttf` | Press Start 2P | CodeMan38 / Press Start 2P Project Authors (cody@zone38.net) | https://fonts.google.com/specimen/Press+Start+2P | SIL Open Font License 1.1 (`fonts/OFL-PressStart2P.txt`, https://scripts.sil.org/OFL) | Readable arcade/pixel display font used for UI text. Reserved font name: "Press Start 2P". |

## Sound effects (SFX only, v1)

All SFX come from the "Retro game sound effects" pack by **Vircon32**, licensed
under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Files were
renamed to Blockfall's slots; audio content is otherwise unmodified. Full
attribution and original filenames are in `sounds/CREDITS.txt`.

Required credit line: *"Retro game sound effects" by Vircon32, licensed under CC BY 4.0.*

| File | Original pack file | Intended use |
|---|---|---|
| `sounds/move.wav` | `SoundClick.wav` | Horizontal move (fresh press only, not DAS repeats) |
| `sounds/rotate.wav` | `SoundJump1.wav` | Piece rotate |
| `sounds/soft-drop.wav` | `SoundCountdown.wav` | Soft drop (throttled tick) |
| `sounds/hard-drop.wav` | `SoundLandHeavy.wav` | Hard drop impact |
| `sounds/hold.wav` | `SoundMechanism.wav` | Hold swap |
| `sounds/lock.wav` | `SoundLand1.wav` | Piece lock/place |
| `sounds/t-spin.wav` | `SoundCoin.wav` | T-spin (replaces line-clear cue) |
| `sounds/line-clear.wav` | `SoundBonus.wav` | Line clear (single/double/triple) |
| `sounds/tetris-clear.wav` | `SoundSpecialSkill.wav` | Tetris / 4-line clear |
| `sounds/level-up.wav` | `SoundStartLevel.wav` | Level up |
| `sounds/game-over.wav` | `SoundGameOver.wav` | Game over / top-out |
| `sounds/sprint-complete.wav` | `SoundReachGoal.wav` | Sprint 40-line completion |

Source: https://opengameart.org/content/retro-game-sound-effects

## App icon

| File | Source | License | Notes |
|---|---|---|---|
| `packaging/macos/Blockfall.icns` | Generated for Blockfall by `packaging/macos/make_icon.py` from the game's Pixel Gem palette | Original project asset (redistributable with project) | macOS bundle icon (`Blockfall.app`). Regenerate with `python3 packaging/macos/make_icon.py`. |
| `assets/icon.png` | Same generator as the bundle icon | Original project asset (redistributable with project) | 512×512 window/Dock icon for runs outside the `.app` bundle. |

## Notes
- The game must start with safe fallbacks if a font or sound file is missing (per `SPECS.md`).
- Do not add assets with unclear redistribution rights.
