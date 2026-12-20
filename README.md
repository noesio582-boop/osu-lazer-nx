# osu!lazer NX

A native **C++ / SDL2 / libnx** open-source rhythm game homebrew for the **Nintendo Switch** (Horizon OS / Atmosphere) inspired by **osu!lazer**.

It brings an authentic **osu!lazer**-style UI (`OsuColour`, `OverlayColourProvider`, sheared carousels, top toolbar, slide-in settings drawer, rising triangles background) running at **60 FPS** directly as a `.nro` homebrew — with **osu!standard** and **osu!mania (1K–9K)**, **200Hz SixAxis gyroscope**, **USB keyboard & mouse**, **multi-touch**, and **custom `.osk` skins**.

![Song Select](screenshots/song_select.jpg)

![osu!mania Gameplay (Long Notes)](screenshots/mania_gameplay_ln.jpg)

![osu!mania Gameplay](screenshots/mania_gameplay_notes.jpg)

## Features

- **Native 60 FPS Horizon OS `.nro`** built with `devkitA64`, `libnx`, `SDL2`, `SDL2_image`, `SDL2_ttf`, `SDL2_mixer`, and `minizip`
- **osu!standard & osu!mania (1K–9K)** with accurate AR/CS/OD/HP formulas, sliders (Bezier, Linear, Perfect Circle, Catmull), spinners, Long Notes (LN), hit-error bar, real HP drain & fail state with Fail overlay, and local best score persistence
- **Grouped Song Select:** beatmap difficulties are grouped under a single song card until clicked/expanded
- **200Hz SixAxis Gyroscope Motion Controls:**
  - Works in Handheld, Pro Controller, Dual Joy-Con, and single Joy-Con modes
  - Adjustable sensitivity (`0.2x`–`4.0x`) + X/Y inversion in **Options → Gyro**
  - Instant recenter by pressing the **Right Stick (`R3`)**
- **Full Remappable Controls:**
  - Remappable controller buttons for **osu!mania** (`4K`–`8K`) with quick 4K presets (`Left/Up/Y/A` and `ZL/L/R/ZR`)
  - Remappable click buttons for **osu!standard**
  - **Hover-to-Select:** moving the gyro/mouse/stick pointer over an option automatically highlights it so pressing `A` always activates what you are pointing at
- **USB Keyboard & Mouse Support:**
  - Plug a USB mouse for aiming, left/right click, middle-click recenter, and scroll-wheel navigation
  - Plug a USB keyboard for menu navigation (`Arrows`, `Enter`/`Space`, `Esc`, `Tab`, `F5`), Standard (`Z`/`X`), and Mania (`DFJK`, `SDFJKL`, `ASDFJKL;`, `Space`)
- **Multi-Touch Support (1:1 `1280x720`):** navigate menus, swipe-scroll the carousel, drag sliders, and tap/hold up to 16 simultaneous fingers in osu!mania
- **Custom Skin Support (`.osk` / folders):**
  - Drop `.osk` files or skin folders into `sdmc:/osuskins/` (or `.osk` into `sdmc:/osumaps/`)
  - Auto-imported on boot or on-demand, source deleted after verified extraction
  - Supports `skin.ini` combo colors, cursor/trail, hitcircles, approach circles, spinner, mania notes/receptors, and hitsounds
  - Switch skins live inside **Options → Skins**
- **Auto Language (EN / ES):** automatically detects your Nintendo Switch console language on boot, with a manual toggle (`Auto` / `Español` / `English`) inside **Options → General**
- **Automatic Beatmap Importer (`sdmc:/osumaps/`):**
  - Drop `.osz` files or beatmap folders in `sdmc:/osumaps/`
  - Imported into `sdmc:/switch/osu-lazer-nx/songs/` and automatically deleted from `osumaps/` once verified
- **Live Input Tester:** built-in **Options → Test** screen for buttons, analog sticks, touch points, gyroscope, USB mouse, and USB keyboard

## SD Card Setup

1. Download `osu-lazer-nx.nro` from the [Releases](../../releases) page.
2. Copy it to:
   ```
   sdmc:/switch/osu-lazer-nx/osu-lazer-nx.nro
   ```
3. *(Optional)* Drop your beatmaps (`.osz` or folders) into:
   ```
   sdmc:/osumaps/
   ```
4. *(Optional)* Drop your skins (`.osk` or folders) into:
   ```
   sdmc:/osuskins/
   ```
5. Launch **osu!lazer NX** from the Homebrew Menu.

*(A playable starter Standard + 4K Mania chart is bundled so you can test right away even before adding maps.)*

## Controls Summary

| Action | Switch Controller | USB Mouse / Keyboard | Touch |
|---|---|---|---|
| Move cursor / Aim | Gyroscope / Right Stick (Left Stick in gameplay) | Mouse movement | Direct touch |
| Recenter cursor | Press `R3` (Right Stick click) | Middle Mouse button | — |
| UI Navigate | D-Pad / Left Stick | Arrow keys / Mouse wheel | Swipe scroll |
| Confirm / Select | `A` / `ZR` / `ZL` | `Enter` / `Space` / Left Click | Tap |
| Back / Collapse | `B` | `Esc` / `Backspace` | Footer button |
| Open Options | `-` (Minus) | `Tab` | Top-left `OPT` |
| Switch Mode / Import SD | `Y` / `X` | `F5` (Import) | Toolbar buttons |
| Standard Click | `ZR` / `ZL` (or `A` / `X`) | Left / Right Click or `Z` / `X` | Direct tap |
| Mania Lanes | Remappable per keycount (`4K`–`8K`) | `DFJK` / `SDFJKL` / `ASDFJKL;` | Multi-touch lanes |
| Pause Gameplay | `+` (Plus) | `Esc` | Top-right `II` |

## Building from Source

Requires [devkitPro](https://devkitpro.org/) with `devkitA64`, `libnx`, and Switch portlibs (`SDL2`, `SDL2_image`, `SDL2_ttf`, `SDL2_mixer`, `SDL2_gfx`, `minizip`, `freetype`, `harfbuzz`, `libpng`, `libjpeg-turbo`, `libwebp`, `libvorbisidec`, `libmodplug`, `libmpg123`, `opusfile`, `zlib`).

1. Download the official open-source UI assets into `romfs/` using the helper script:
   ```bash
   ./scripts/fetch_assets.sh
   ```
   *(Or on Windows PowerShell: `.\scripts\fetch_assets.ps1`)*
2. Build the `.nro`:
   ```bash
   make -j$(nproc)
   ```

## Credits & License

- Author: **noesio582**
- UI design palette, iconography, textures, and sounds sourced from the open-source [`ppy/osu-resources`](https://github.com/ppy/osu-resources) repository
- Font: [Exo 2](https://fonts.google.com/specimen/Exo+2) (SIL OFL)
- Licensed under the **MIT License** — see [LICENSE](LICENSE).
- *Note: This is an unofficial open-source homebrew project and is not affiliated with ppy Pty Ltd or Nintendo.*
