# Achievements

The game frontend checks the running title against an achievement set after every frame and
shows a top-screen notice for each unlock. Nothing is sent anywhere: sets and unlocks are files
on the card.

**Status: not in a release, and never run on the device.** The host test passes and every
part compiles for the device (see `.github/workflows/achievements.yml`).

## Parts

| Path | What it is |
| --- | --- |
| `engine/` | The engine and its C interface, copied unchanged from [Peel-3DS-Achievements](https://github.com/ievy3/Peel-3DS-Achievements) at `6072e7323e1d72aee1601f144f642acf3ce9a9af` |
| `rcheevos/` | The offline runtime of [rcheevos](https://github.com/RetroAchievements/rcheevos) v12.5.0 that evaluates triggers (MIT, see `rcheevos/LICENSE`). Only `include/`, `src/rcheevos/`, `rc_compat`, `rc_util` and `rhash/md5` |
| `shim/` | Lets the engine include the core's `externals/json/json.hpp` under its usual name |
| `ach-front.h` | Included by `peel.c`: finds the set of the title, runs the engine, makes the notice |
| `peel_memory_core.inc`, `peel_memory.h` | Two functions for the core that read the game's memory |
| `test-front.c`, `test.sh` | Host test |

## The core

The engine needs to read the game's memory, and the pinned r35net cores have no function for
that. `peel_memory_core.inc` adds `peel_game_title_v1` and `peel_memory_read_v1`. It is only
appended to the core when `state/build-core.sh` runs with `PEEL_ACH_CORE=1`, so that a normal
build still produces the pinned cores byte for byte. Making it the default needs a new core
revision with new hashes.

The frontend looks both functions up with `dlsym`. With a core that lacks them, achievements
are off and nothing else changes.

## Files on the card

| Path | Contents |
| --- | --- |
| `/data/peel/achievements/sets/<TITLE_ID>.json` | The set of a title. No file, no achievements |
| `/data/peel/achievements/progress/<TITLE_ID>.json` | What the player unlocked, written on every unlock |

`PEEL_ACH_DIR` replaces `/data/peel/achievements`. `PEEL_ACHIEVEMENTS=0` switches the feature
off.

A set gets there by hand, or from the library: **Game details → Achievement set** fetches the
set of that one game from <https://ievy3.github.io/Peel-3DS-Achievements/> when the user asks
for it (see [LIBRARY-TOOLS.md](../LIBRARY-TOOLS.md#achievement-sets)). A running game never
downloads anything.

## Behaviour

- An achievement can not unlock on the first frame it is checked, and everything the engine
  counted is forgotten when a save state is loaded. Unlocks are kept.
- One notice shows at a time, for three seconds. Further unlocks wait their turn.
- Memory is only read, straight from the pages behind the game's process, without the side
  effects a read by the game has. A page the renderer keeps a texture or render target in may
  not yet hold what the GPU last drew. Addresses are virtual addresses of the game's process.
- While the game's memory can not be read (the title is starting or restarting) nothing is
  judged, and the engine starts over when it can be read again.
- An unlock notice that another notice replaces comes back after it.

## Known gaps

- A game that resets itself without its process going away is not noticed: what the engine
  counted before the reset is kept.
- The progress file is written on the thread that runs the game. A slow card can cost a few
  frames at the moment of an unlock.

## Test

```sh
bash standalone/ach/test.sh /path/to/extracted-source
```
