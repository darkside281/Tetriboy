# TETRIBOY NEO

A modern retro handheld falling-block puzzle game for **Linux** and **Android**, featuring **PC ↔ Android LAN crossplay**, **VS CPU** mode, **6 solo game modes**, **6 color themes** (including **Cyberpunk** & **Aurora**), synthesized chiptune & Ogg Vorbis music, and full keyboard, mouse, touch, and gamepad support.

## Pre-built Downloads
Ready-to-run binaries are available in [`releases/`](releases/) and on the [Releases](https://github.com/darkside281/Tetriboy/releases) page:
- **Linux x86_64 AppImage**: `releases/Tetriboy_Neo-x86_64.AppImage`
- **Android APK**: `releases/Tetriboy_Neo.apk`

## Game Modes
- **Solo Modes**:
  - **Marathon**: Classic endless mode
  - **40-Line Sprint**: Clear 40 lines as fast as possible
  - **Ultra (2 Min)**: Highest score in 2:00
  - **Garbage Survival**: Start with 3 garbage rows and dig down as new garbage rises
  - **Invisible**: Locked blocks fade out and flash on line clears
  - **Zen / Chill**: Relaxed pace with no game over
- **VS CPU**: Play solo against an AI opponent (`EASY`, `MEDIUM`, `HARD`)
- **LAN Co-op / VS**: Host or join on TCP port `7890` with automatic Wi-Fi discovery (UDP `7891`), live opponent mini-board, garbage line attacks, and mirrored pause/quit

## Building from Source
### Linux PC (`pc/`)
Requires `g++`, `sdl2`, `cairo`, `pangocairo`, and `libvorbisfile`:
```bash
cd pc
make -j4
./tetriboy
```
To build the AppImage:
```bash
cd pc
make appimage
```

### Android (`android/`)
```bash
cd android
./gradlew assembleDebug
```
