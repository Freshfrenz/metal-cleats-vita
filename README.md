# Metal Cleats: Tactical Autograph Operations (PS Vita)

Source code of the PS Vita homebrew game **Metal Cleats**, version 0.90
(early release, work in progress). A humorous stealth game without
violence: Milan sneaks through four levels on match day to get his hero's
signature on a pair of boots.

The game uses its own small engine in C++. On the Vita it draws with
vitaGL; on macOS and Linux it runs with SDL2 and desktop OpenGL, which is
handy for testing.

This repository holds the **code only**. The game data (levels, sprites,
textures, sound) is not included; you take it from the released VPK
(see below).

Made with the help of AI (Claude by Anthropic). Inspired by Hitman,
Metal Gear Solid and Japanese RPGs.

## Getting the game data

A VPK is a zip file. Download `metalcleats.vpk` from the [releases](https://github.com/Freshfrenz/metal-cleats-vita/releases) and
extract its `data` folder into the root of this repository:

```
unzip metalcleats.vpk "data/*" -d .
```

You should now have `data/audio`, `data/levels`, `data/sprites`,
`data/tex`, `data/text` and `data/ui` next to `src`.

## Building for PS Vita

Requirements: [VitaSDK](https://vitasdk.org) with vitaGL and its
dependencies (`vdpm vitaGL`).

```
export VITASDK=/usr/local/vitasdk      # wherever you installed it
export PATH=$VITASDK/bin:$PATH
cmake -B build-vita -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build-vita
```

Result: `build-vita/metalcleats.vpk`. Run the cmake configure step again
after adding data files, because the file list is collected at configure
time.

On the Vita, vitaGL needs `ur0:data/external/libshacccg.suprx`
(extract it with ShaRKF00D; it cannot be distributed).

### Using your own vitaGL, vitaShaRK or math-neon

These libraries are LGPL 3.0 and are linked statically. To use a modified
version, build and install it into your VitaSDK (replacing
`libvitaGL.a`, `libvitashark.a` or `libmathneon.a` in
`$VITASDK/arm-vita-eabi/lib`) and rebuild the game as above.

## Building for macOS or Linux

Requirements: CMake, a C++17 compiler, SDL2 and OpenGL
(macOS: `brew install sdl2 cmake`; Debian/Ubuntu:
`sudo apt install libsdl2-dev cmake build-essential`).

```
cmake -B build && cmake --build build
./build/metalcleats
```

Run it from the repository root so it finds `data/`.

Keyboard: WASD walk, Shift run, C sneak, E or Space use (X), Q throw (O),
F phone (Triangle), Tab photo (L), Esc or Enter pause. A game controller
works too.

## Controls on the Vita

| Button | Action |
| --- | --- |
| Left stick | Walk (all the way: run) |
| X | Use, talk, pick up |
| Circle | Throw a can |
| Square | Sneak |
| Triangle | Phone |
| L | Photo |
| START | Pause |

## Layout

* `src/main.cpp` main loop, title screen and menus
* `src/game.cpp` the game: player, objects, interaction, drawing, UI
* `src/guards.cpp` guards: patrols, vision, chasing, searching
* `src/story.cpp` the story and scripted events of each level
* `src/level.cpp` level loading, navigation and walkers
* `src/world.cpp` navigation grid, A* paths and line of sight
* `src/atmos.cpp` atmosphere: shadows, birds, leaves, light
* `src/photo.cpp`, `src/radio.cpp` photo spots and radios
* `src/gfx.cpp` drawing helpers, textures, font
* `src/audio.cpp` sound mixing (SDL2 on PC, SceAudio on the Vita)
* `src/plat.cpp` platform layer (window, input, files)
* `src/save.cpp` saves and settings
* `tools/comic/` the intro comic: each `pN.py` draws one panel as SVG (needs
  `rsvg-convert`, Pillow and the fonts Bangers and Comic Neue) and writes
  `out/pN.png` at 880x464, which goes to `data/ui/intro_N.png`.
* `tools/` the scripts that converted the levels, sprites, textures and
  sound from the original Godot version of the game. They need that
  original project and are included for reference.

## Per level data files (`data/levels`)

`.mcl` geometry, `.env` fog, sun and lamps, `.photo` photo spot,
`.radio` radios, `.walkers` people walking routes, `.dress` other
clothing, `.crowd` crowd clothing, `.decor` doorways.

## Test options (PC)

Environment variables used for automated testing, for example
`MC_LEVEL=2` (start in level 2), `MC_ALL_LEVELS=1` (open every level),
`MC_NOGUARDS=1` (no guards), `MC_FRAMES=600` (quit after 600 frames).
`MC_FILM="x,z;x,z!;..."` walks Milan along one smooth line through the points
(used for the trailer; `!` press X, `l` press L, `s` sneak, `r` run, `w2` wait),
and `MC_MAPFILE=map.txt` writes the walk grid and boxes of a level for a map.
See `src/game.cpp` and `src/main.cpp` for the full list.

## Licences

The code in this repository (`src`, `tools`, `CMakeLists.txt`) is released
under the MIT licence, see `LICENSE`. The game data (art, levels, story,
texts, sound and music in the VPK) is **not** covered by the MIT licence:
all rights reserved, free to download and play.

See the `LICENSES` folder for the third party libraries and assets
(vitaGL, vitaShaRK and math-neon: LGPL 3.0; stb: public domain or MIT;
Open Sans: OFL 1.1; Quaternius and Poly Haven assets: CC0).

Metal Cleats is a fan made, non commercial homebrew game. All clubs,
people and names in it are fictional. Not affiliated with or endorsed by
Sony.
