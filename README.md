<p align="center">
  <img src="pc/assets/logo.svg" width="110" alt="Tetriboy Neo Logo" />
</p>

<h1 align="center">Tetriboy Neo</h1>

<p align="center">
  A clean, fast, modern retro handheld falling-block puzzle game for <strong>Linux</strong>, <strong>Android</strong>, and <strong>Windows</strong> — featuring <strong>PC ↔ Android LAN crossplay</strong>, <strong>VS CPU</strong>, <strong>6 solo game modes</strong>, and <strong>6 curated color themes</strong>.
</p>

<p align="center">
  <strong>100% Free &amp; Open Source</strong> &nbsp;·&nbsp; <strong>No Ads or Telemetry</strong> &nbsp;·&nbsp; <strong>Cross-Platform LAN</strong> &nbsp;·&nbsp; <strong>Gear Lever AppImage Updates</strong>
</p>

---

## Everything Included — Free, Out of the Box

Every mode, theme, and multiplayer feature is unlocked from day one with no ads, no accounts, and no tracking:

- **6 Solo Game Modes** — Play classic **Marathon**, race the clock in **40-Line Sprint**, chase points in **Ultra (2 Min)**, dig out in **Garbage Survival**, test memory in **Invisible**, or unwind in **Zen / Chill**.
- **VS CPU Mode** — Battle an AI opponent (**Easy**, **Medium**, or **Hard**) with a live opponent mini-board, garbage line attacks, and counter-canceling.
- **PC ↔ Android LAN Crossplay** — Host or join over local Wi-Fi on TCP port `7890` with **automatic UDP discovery** (`7891`), live mini-board sync, and mirrored pause/quit.
- **6 Curated Color Themes** — Switch instantly between **Olive Neo**, **Pocket Ice**, **Neon OLED**, **Sunset Retro**, **Cyberpunk**, and **Aurora** (inspired by the app icon).
- **Custom Chiptune & Piano Audio** — 3 full chiptune tracks, **Chiptune Mix** random shuffle, **Piano** Ogg Vorbis playback, and real-time synthesized retro SFX.
- **Play Your Way** — Full **Keyboard**, **Mouse** (menu hover, click & scroll), **Android Touch** (swipe to move/drop + tap to rotate + on-screen pad), and **Gamepad / Controller** support with hotplugging.
- **T-Spins, Stats & Personal Bests** — T-Spin detection, Back-to-Back & Combo bonuses, post-match **PPS / LPM** stats, and persistent per-mode records.

---

## Downloads

Pre-built binaries are available in [`releases/`](releases/) and on the [Releases](https://github.com/darkside281/Tetriboy/releases/tag/v1.0.0) page:

- **Linux (`x86_64` AppImage)**: `Tetriboy_Neo-x86_64.AppImage` *(includes Gear Lever / `zsync` auto-update metadata)*
- **Android (`APK`)**: `Tetriboy_Neo.apk`
- **Windows (`x86_64` ZIP)**: `Tetriboy_Neo-Windows-x86_64.zip` *(built via GitHub Actions)*

---

## Controls

| Action | Linux / Windows | Android | Gamepad |
|---|---|---|---|
| Move Left / Right | `←` / `→` or `A` / `D` | Swipe Left / Right or D-Pad | D-Pad / Left Stick |
| Soft Drop | `↓` or `S` | Swipe Down or `▼` | D-Pad Down / Stick Down |
| Hard Drop | `Space` | `DROP` | D-Pad Up |
| Rotate CW / CCW | `↑` / `X` · `Z` | Tap Screen / `↻` · `↺` | `A` / `X` · `B` |
| Hold Piece | `C` / `Shift` | `HOLD` | `Y` / `LB` / `RB` |
| Pause / Options / LAN | `P` · `O` · `L` | On-screen buttons | `Start` · `Back` |
| Theme / Ghost / Music / SFX | `T` · `G` · `B` · `M` | Options Menu | Options Menu |
| Fullscreen | `F11` or Options | Fullscreen | — |

---

## Building from Source

### Linux PC (`pc/`)
Requires `g++`, `sdl2`, `cairo`, `pangocairo`, and `libvorbisfile`:
```bash
cd pc
make -j4
./tetriboy
```
To build the AppImage (requires `appimagetool`):
```bash
cd pc
make appimage
```

### Android (`android/`)
```bash
cd android
./gradlew assembleDebug
```
