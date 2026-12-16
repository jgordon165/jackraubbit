# Jackraubbit

A Lua recompilation of the DOS game **Jazz Jackrabbit** (Epic MegaGames, 1994).

The engine is C++20 on SDL2. It reads the original's data files, draws the 320×200 VGA screen, mixes the sound effects, plays the PSM music (libxmp) and handles input. The game itself (menus, levels, Jazz, enemies, pick-ups, the panel) is Lua in `scripts/`, so you can change it without rebuilding.

**No game data is included.** Jackraubbit loads the files of your own copy of Jazz Jackrabbit: the shareware episode (Turtle Terror) or the full game.

## Status

Early. What works today:

- The original's files, decoded and checked against the shareware release (`src/formats/`, `docs/formats.md`): tilesets, levels, tile masks, sprites, animations, events, paths, bullets, menus, the panel, fonts, planet names and sound effects
- Music: the original's PSM songs (Epic MegaGames MASI modules) through libxmp, where the original plays them: the menu theme and each level's own song (faster while Jazz has fast feet)
- The original's cutscenes (`.0SC`), animated, with their texts, music and sounds: the STARTUP intro before the menu, Instructions and Order Info, LEVEL CLEAR after a level, the episode's ending story, and the goodbye screen on Exit Game
- "Now approaching": the world's planet growing out of the dark before its first level
- The end of a level: time bonus counted into the score, enemies %, items %, perfect, score, then the white-out
- The original main menu (its picture and highlight), the episode menu (with each episode's picture; episodes not in your data are dimmed) and the difficulty menu (Easy, Medium, Hard, Turbo), Jazz's face dissolving into the next as the difficulty changes
- Levels, played in the original's 64 steps a second and its fixed point: Jazz's walking, running, jumping (higher when running), falling, swimming, looking up and down, slopes and one-way floors, springs, floating, belts, warps and spikes; hits, death and lives
- The sky (its palette and the sun or moon), the parallax and diagonal backgrounds, and every colour cycle the original runs
- Events: enemies that walk, follow paths, swing, chase, fly and shoot; pick-ups (gems, carrots, extra lives, ammo, rapid fire, fast feet, shields, the airboard, invincibility, checkpoints); moving platforms and bridges; destructible blocks; the level end
- Jazz's weapons from each level's bullet table: blaster, toaster, launcher (two shots), bouncers, TNT; weapon changing; rapid fire
- The panel: score, time, lives, world and level, ammo picture and count, the energy bar
- Level to level by the links in each level, to the end of the episode; a saved game (the level reached) for Load Game
- Setup options (music and sound volume) saved between runs

Still to come (roughly in order): the guardians at the end of each episode, thrown bullets, birds, the bonus stages, the demos and the original's options menus. `docs/formats.md` lists what is known and what isn't yet.

## Riff

Riff is Jazz's sidekick, a new character made for Jackraubbit: a young flying squirrel who idolizes Jazz (that's a homemade copy of Jazz's bandana he's wearing) and tags along on his campaigns. He's original art, drawn by `tools/make_riff.py` in the colours Jazz's own sprites use, so he fits every world's palette.

- **Small and quick:** a smaller hitbox and faster running than Jazz, but a lower jump.
- **Glide:** hold jump while falling and he spreads his flaps and floats down, across gaps Jazz can't clear.
- **Team Throw:** Jazz can toss him high and forward, onto ledges out of reach. Riff lands in the lead.

After the difficulty, **Who Plays** picks how:

| Mode | How it plays |
|---|---|
| Jazz | The original game |
| Jazz and Riff | A tag team, Donkey Kong Country style. One leads and the other follows. Swap any time (Tab, Left Shift or Y); Jazz throws Riff (T or RB). When the lead runs out of energy he tumbles out of the level and the other carries on with full energy, with no life lost. A checkpoint or a full-energy carrot brings him back. Energy, ammo and score are shared. |
| Two players | Co-op. Player 2 is Riff on the second controller (or I J K L to move, U jump, O fire, Y change weapon). The view stays between the two and brings a partner who's fallen far behind back up. A player who dies comes back at the other, blinking, if there are lives left. Score and lives are shared, and either player reaching the exit finishes the level. |

## Running

1. Get Jazz Jackrabbit. Unzip the shareware (or copy your full game's folder): you need the files beside `JAZZ.EXE` (`MENU.000`, `PANEL.000`, `BLOCKS.000`, `LEVEL0.000`, `SOUNDS.000`, the `.PSM` songs and the rest).
2. Put them next to `jackraubbit` (or in a `JAZZ` or `data` folder beside it), or run `jackraubbit --data <folder>`.

| Key | Action |
|---|---|
| Arrows / left stick / D-pad | Run; up and down look (and steer the airboard, swim) |
| Alt / A | Jump (swim up) |
| Space / X / right trigger | Fire |
| Ctrl / B / LB | Change weapon |
| Esc / START | Game menu (Continue / Quit game) |
| Tab / Left Shift / Y | Tag team: swap Jazz and Riff |
| T / RB | Tag team: Jazz throws Riff |
| P | Pause |
| F11, Alt+Enter | Fullscreen |
| F12 | Screenshot (BMP) |

The keys are the original's (Alt jumps, Space fires, Ctrl changes weapon).

Command line: `--data DIR`, `--scripts DIR`, `--scale N`, `--fullscreen`, `--level LEVELn.xxx` (straight into a level), `--autoplay` (runs right, jumping and firing, for tests), `--headless TICKS`, `--selftest`. `JR_SHOT="n:file.bmp,..."` saves the screen after update `n`.

`jackraubbit-tool info|level|dump <data dir> [...]` looks inside the data files; `dump` writes tilesets, level maps, sprite sheets, menus and fonts as BMP pictures.

## Xbox 360

For a console that runs unsigned code. There are two builds, both from the `xbox360` workflow:

- `jackraubbit-xbox360-xex.zip`: a normal title, `jackraubbit.xex` (built with xsdk). Launch it from the dashboard, Aurora or a file manager on BadUpdate + FreeMyXe, RGH or JTAG.
- `jackraubbit-xbox360-xell.zip`: `jackraubbit.elf32` for XeLL (LibXenon).

Copy the `jackraubbit` folder to a FAT32 USB stick (or the hard drive), then put your Jazz Jackrabbit files in `jackraubbit/data/`. Controls: stick/D-pad run and look; A jump; X or right trigger fire; B or LB change weapon; START the game menu. EXIT GAME on the main menu goes back to what started it (Aurora, say; `dashboard.txt` and the README inside each package explain). The `aurora/` folder has Jackraubbit's own art for Aurora (its title ID is `4A415A5A`, "JAZZ").

To build: `cmake -DCMAKE_TOOLCHAIN_FILE=platform/xenon/toolchain.cmake` (LibXenon, in the `free60/libxenon` image) or `-DCMAKE_TOOLCHAIN_FILE=<xsdk>/cmake/xsdk.cmake`. `-DJR_XENON_SIM=ON` builds the same SDL and layout on a PC for testing (`XENON_SIM_*` variables in `platform/xenon/xenon_platform_sim.c`). The platform layer is shared with Raptua and Meguarace.

## Building

CMake 3.20+ and a C++20 compiler. SDL2, Lua 5.4 and libxmp are fetched and built statically.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build            # format tests, Lua self-tests, boot to the no-data screen
```

With `-DJR_DATA=<your Jazz folder>` the tests also decode your files, play the menu music and boot into the first level.

## Pipelines

| Workflow | What |
|---|---|
| `CI-build` | every push: Linux (GCC and Clang), macOS (arm64) and Windows (x64), with the tests |
| `release-all` | a `v*` tag: Windows x64 and x86, Linux x64, macOS arm64 and x86_64 zips, attached to a GitHub release |
| `xbox360` | the `.xex` (xsdk), the XeLL `.elf32` (LibXenon) and the Linux stand-in run for 300 frames; a `v*` tag attaches the two packages to the release |

## Layout

```
src/            the engine: SDL window, mixer, input, the Lua API (lua_api.cpp)
src/formats/    the data files (no SDL, no Lua), used by the tools and tests too
scripts/        the game, in Lua: scenes/ (menus, play), game/ (level, player, events)
platform/xenon/ the Xbox 360 platform layer (SDL drivers, xsdk / LibXenon, dashboard exits)
tools/          the icon, the Aurora art and Riff's sprites (all drawn from scratch)
docs/           formats.md
```

## Credits

The game's formats and behaviour follow OpenJazz (AlisterT/openjazz, GPL-2.0), the open reimplementation of Jazz Jackrabbit's engine, which served as the reference. Music by libxmp (MIT). Jazz Jackrabbit is © Epic MegaGames; its data is not part of this repository.
