# Achievements

The game frontend checks the running title against an achievement set after every frame and
shows a top-screen notice for each unlock. Nothing is sent anywhere: sets and unlocks are files
on the card.

**Status: not in a release.** An LG V50 ran the first version. The Android build was tried in an
emulator with Pokémon Y and a draft from Peel-Achievements: achievements unlocked while playing,
with the notice, the list in the pause menu and the progress file. Loading a state, also the
automatic one, gives no notice: what the state is past counts as unlocked from the save. The host
test passes. This version has not been run on a handheld.

## Parts

| Path | What it is |
| --- | --- |
| `engine/` | The engine and its C interface, copied unchanged from [Peel-Achievements](https://github.com/ievy3/Peel-Achievements) at `7b347765ef95ce8b5f52db539adc79bebe35bdf1` |
| `rcheevos/` | The offline runtime of [rcheevos](https://github.com/RetroAchievements/rcheevos) v12.5.0 that evaluates triggers (MIT, see `rcheevos/LICENSE`). Only `include/`, `src/rcheevos/`, `rc_compat`, `rc_util` and `rhash/md5` |
| `shim/` | Lets the engine include the core's `externals/json/json.hpp` under its usual name |
| `ach-front.h` | Included by `peel.c`: finds the set of the title, runs the engine, makes the notice |
| `peel_memory_core.inc`, `peel_memory.h` | Two functions for the core that read the game's memory |
| `test-front.c`, `test.sh` | Host test |

The list is `src/menu/ach-menu.h`: a row of its own in the pause menu, with how many are unlocked,
and a fourth tab of the tools. Both are only there when the core can read the game's memory. `test-device/play-card/test-ach.h` draws it in the
menu test.

## The core

The engine needs to read the game's memory, and the pinned r35net cores have no function for
that. `peel_memory_core.inc` adds `peel_game_title_v1` and `peel_memory_read_v1`. It is only
appended to the core when `state/build-core.sh` runs with `PEEL_ACH_CORE=1`, so that a normal
build still produces the pinned cores byte for byte. Making it the default needs a new core
revision with new hashes. `platforms/android/build-core.sh` takes the same switch.

The frontend looks both functions up with `dlsym`. With a core that lacks them, achievements
are off and nothing else changes.

## Files on the card

| Path | Contents |
| --- | --- |
| `/data/peel/achievements/sets/<TITLE_ID>.json` | The set of a title. No file, no achievements |
| `/data/peel/achievements/progress/<TITLE_ID>.json` | What the player unlocked, written on every unlock |

These are the paths on the RG DS. On the Duo Lite the folder is `/data/peel-duolite/achievements`,
on Android `Peel/achievements` in the shared storage. `PEEL_ACH_DIR` names another folder.
`PEEL_ACHIEVEMENTS=0` switches the feature off. The library sets it when **Achievements** is off in
Settings, System: then the pause menu has no row and no tab for them, and nothing is judged. What
is unlocked already stays in the progress file.

A set gets there by hand. The library can not fetch one yet. Peel never downloads anything for a
running game.

## Behaviour

- An achievement can not unlock on the first frame it is checked, and everything the engine
  counted is forgotten when a save state is loaded. Unlocks are kept.
- One notice shows at a time, for three seconds: the title, what it is worth and how many are
  unlocked now. Further unlocks wait their turn.
- Titles and descriptions are in the language of the menu where the set has it, and in English
  otherwise. The language is read when the game starts.
- What a save is past already when it is loaded counts as unlocked where the set knows how to tell.
  There is no notice, and the list says "From save" where the day would be.
- Y in the list resets the game's achievements, after a question that only A answers with yes. The
  file of before the last reset is kept as `progress/<TITLE_ID>.json.before-reset`; to go back, put it in the place of
  the other while the game is not running. After a reset nothing is credited from a save any more, or
  everything would be back at once. The save of the game is not touched.
- The list opens at the first locked achievement after the last unlock. X hides what is unlocked,
  and a direction that is held goes on. What the game stops offering at some point is marked.
- Memory is only read, straight from the pages behind the game's process, without the side
  effects a read by the game has. A page the renderer keeps a texture or render target in may
  not yet hold what the GPU last drew. Addresses are virtual addresses of the game's process.
- While the game's memory can not be read (the title is starting or restarting) nothing is
  judged, and the engine starts over when it can be read again.
- An unlock notice that another notice replaces comes back after it.

## Known gaps

- A game that resets itself without its process going away is not noticed: what the engine
  counted before the reset is kept. The drafts for Pokémon guard against it themselves.
- The progress file is written on the thread that runs the game. A slow card can cost a few
  frames at the moment of an unlock.

## Test

```sh
bash test-device/ach/test.sh /path/to/extracted-source
```
