# Megacraft-SDL-port

Strata is a native 2D block sandbox in C++20 with artwork and audio from the Megacraft preview. A seed determines the terrain, caves and resources. Mine materials, build shelters and place lanterns to light the underground. The main loop updates movement, the day cycle, hunger and health. The land is 8,191 buildable cells wide and has 176 buildable vertical cells.

Megacraft's public function reference informed the choice of systems. Strata uses its own gameplay rules, world generation and versioned save format. Its implementation covers one offline world, keyboard and mouse controls, and two crafting recipes. Multiplayer, bosses, dimensions, and legacy save import are outside this build.

[Reference](https://github.com/Benno111/AppStore/blob/main/Apps/Megacraft/doku/function-reference/Megacraft-function-reference.html)

## Download a build

Open a successful [GitHub Actions run](https://github.com/Benno111/Megacraft-SDL-port/actions), then choose the artifact for your platform. Extract the archive inside the download and run `strata` or `strata.exe`. Keep the `assets` directory beside the executable. The Linux build targets baseline x86-64 and is built on Ubuntu 22.04. It needs glibc 2.35 or newer and the SDL2 runtime package (`libsdl2-2.0-0` on Ubuntu).

## Build and run

Install CMake 3.24 or newer and a C++20 toolchain, such as Visual Studio 2022, Apple Clang 15 or GCC 12. CMake uses an installed SDL2 2.0.18 or later when it finds its CMake package. Otherwise, configure downloads SDL2 2.32.10 from GitHub and verifies the archive hash. To build offline, install SDL2 ahead of time or point `FETCHCONTENT_SOURCE_DIR_SDL2` at an extracted SDL2 checkout.

On Debian or Ubuntu, installing `build-essential cmake libsdl2-dev` provides SDL2 with the desktop video drivers. A Linux source build of SDL2 needs development headers for an enabled video backend such as X11 or Wayland to open a desktop window.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run `./build/strata` with a single-configuration generator. Choose Play and then New World or Load World. The new-world screen lets you edit the seed before opening the world. For the standard Visual Studio generator, run `.\build\Release\strata.exe` from PowerShell. Use `--seed 42` to open a fresh world directly with a specified seed. This changes the active world only. Pressing F5 then writes the active world to the single local save slot.

## Controls

| Input | Action |
| --- | --- |
| A/D or arrow keys | Move |
| W or Space | Jump |
| Left click | Mine a highlighted block or collect a plant |
| Right click | Place the selected material next to an existing tile |
| 1–9, mouse wheel, or hotbar click | Select a material |
| C | Craft four panels from two reeds |
| V | Craft two lanterns from one fiber and one amber |
| F | Eat one reed |
| P or Esc | Pause or resume |
| M | Toggle music and sound effects |
| F1 | Show controls |
| F5 / F9 | Save / load |
| R | Respawn after dying |

The rows of hearts and food icons show health and hunger. Plants grow on the surface, while amber is found in deep stone. Positions, inventory, health, hunger, time and block edits are saved under SDL's per-user preferences directory as `world.strata`. Load World opens that slot when present. Use F5 before closing to keep changes.

## Megacraft resources

The build copies the bundled `assets/` directory beside the executable. Keep them together when moving a build. The game resolves the directory relative to its executable. The preview assets were converted to BMP and PCM WAV for loading through SDL2.

| In Strata | Megacraft preview source |
| --- | --- |
| Moss, silt, shale | Renderer grass overlay and soil, soil, rock |
| Reed, fiber, panel | Renderer grass_grown, cropped grass_grown, wood |
| Lantern, amber, world boundary | Renderer torch, Undergold, Obsidian |
| Player and HUD | Renderer head, body and limb layers, H_0 through H_2, f_0, F_1 and F_2 |
| Title, world selection, and world creation | Static captures from the original preview at 960 × 600 |
| Sky backdrop | Stage overworldBackdrop |
| Mining and placement | Game Grass, Dirt, Stone |
| Eating and crafting | Stage Snare Beatbox1 and Game Finger Snap |
| Music | music Overworld |

[Source preview package](https://github.com/Benno111/AppStore/blob/35c16da95fc3e37523082d19fc9f716aad577ed9/Apps/Megacraft/Megacraftpreview.osapp)

## Verification

The world test covers deterministic terrain, movement and collisions, mining, placement, crafting, hunger, save replacement and rejection of malformed saves. The SDL smoke test opens the bundled textures and sound files using dummy video and audio drivers, draws three frames and exits.

## Comparison with Megacraft preview

The native title screen, world selector, and world creation screen use static art captured from the original preview. Native Play → New World accepts a numeric seed. The original title's letter animation, editable world name, game modes, and full settings UI are pending. The native world selector currently has one local save slot.

The native Windows, macOS, and Linux build configuration is shared. The side-by-side run used Chromium and native SDL2 on Linux. It confirmed the original's menu flow and exercised the native seed field, movement, W for jump, P for pause, slot 9, and local save/load. The Chromium preview did not reach a stable playable world during the comparison, so the resulting gameplay images are not a matched-seed or frame-accurate test.

Matching the original terrain for a given seed, its movement and block interaction timing, inventory crafting grid, saves, dimensions, and boss progression remains separate porting work.
