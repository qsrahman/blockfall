# Assets

Only redistributable assets used by Blockfall are stored in this directory.
Every third-party asset must have a clear source and license.

## Font

| File | Source | Author | Source URL | License | Notes |
|---|---|---|---|---|---|
| `fonts/PressStart2P-Regular.ttf` | Press Start 2P | CodeMan38 / Press Start 2P Project Authors (cody@zone38.net) | https://fonts.google.com/specimen/Press+Start+2P | SIL Open Font License 1.1 (`fonts/OFL-PressStart2P.txt`, https://scripts.sil.org/OFL) | Readable arcade/pixel display font used for UI text. Reserved font name: "Press Start 2P". |

## Sound effects (SFX only, v1)

These SFX are original WAV effects generated for Blockfall (no third-party audio samples). They may be redistributed with this project.

| File | Source | License | Intended use |
|---|---|---|---|
| `sounds/rotate.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Piece rotate |
| `sounds/lock.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Piece lock/place |
| `sounds/line-clear.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Line clear (single/double/triple) |
| `sounds/tetris-clear.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Tetris / 4-line clear |
| `sounds/level-up.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Level up |
| `sounds/game-over.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Game over / top-out |
| `sounds/sprint-complete.wav` | Generated for Blockfall (synthesized tone) | Original project asset (redistributable with project) | Sprint 40-line completion |

## Notes
- The game must start with safe fallbacks if a font or sound file is missing (per `SPECS.md`).
- Do not add assets with unclear redistribution rights.
