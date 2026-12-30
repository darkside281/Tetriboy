# TETRIBOY NEO

A native Linux falling-block puzzle game inspired by classic handheld consoles, modernized with a luminous backlit LCD aesthetic, smooth vector/beveled blocks, particle effects, SRS rotation, and synthesized chiptune audio.

## Features
- **5 Curated Themes** (`T` to switch):
  - **OLIVE NEO**: Classic olive-sage handheld palette reimagined with luminous OLED contrast & subtle dot-matrix scanlines
  - **POCKET ICE**: Monochrome silver-blue backlit LCD
  - **NEON OLED**: Modern dark-mode arcade with glowing tetrominoes
  - **SUNSET RETRO**: Warm retro-modern color palette
  - **CYBERPUNK**: Futuristic neon 2099 look with electric cyan, hot magenta, and acid-lime blocks
- **VS CPU Mode** (`VS CPU` on Main Menu):
  - Play the full 2-player versus experience solo against an AI opponent (`EASY`, `MEDIUM`, or `HARD` in Options)
  - Live CPU mini-board, garbage line attacks, and counter-canceling
- **Local Network Multiplayer (LAN)** (`L` to open):
  - Host a match on port `7890` or join by IP (default `127.0.0.1` for local testing, or any LAN IP)
  - Live opponent mini-board & score/lines display
  - Clearing 2+ lines sends garbage lines to the other player (Double = 1, Triple = 2, Tetris = 4, plus Back-to-Back/Combo bonuses), with incoming garbage warning bar & counter-canceling
- **Modern Tetris Gameplay**:
  - 7-bag randomizer & Super Rotation System (SRS) with wall kicks
  - Ghost piece, Hold piece (`C` / `Shift`), Next 3 pieces preview
  - Combos, Back-to-Back Tetris bonuses, lock delay, and tuned DAS/ARR
  - Persistent high score saved to `~/.local/share/tetriboy/highscore.dat`
- **Synthesized Chiptune Audio**:
  - Real-time retro handheld-style pulse/triangle/noise SFX (`M` to toggle)
  - Chiptune background music (`B` to toggle)

## Controls
| Key | Action |
|---|---|
| `←` / `→` or `A` / `D` | Move left / right |
| `↓` or `S` | Soft drop |
| `Space` | Hard drop |
| `↑` / `W` / `X` | Rotate clockwise |
| `Z` | Rotate counter-clockwise |
| `C` / `Shift` | Hold piece |
| `G` | Toggle ghost piece (landing preview) |
| `O` | Open / close Options Menu |
| `L` | Open / close LAN Multiplayer Menu |
| `P` / `Esc` | Pause / Resume |
| `T` | Cycle color theme |
| `M` | Toggle sound effects |
| `B` | Toggle background music |
| `F11` | Toggle fullscreen |

### Gamepad / Controller
Any SDL2-compatible controller (Xbox, PlayStation, Switch Pro, 8BitDo, etc.) works automatically with hotplugging:
- **D-Pad / Left Stick**: Move & Soft Drop (`D-Pad Up` = Hard Drop)
- **A / X**: Rotate CW (or Confirm in menus)
- **B**: Rotate CCW (or Back in menus)
- **Y / LB / RB**: Hold piece
- **Start**: Start / Pause
- **Select / Back**: Options Menu

## Build & Run
```bash
make
./tetriboy
```
