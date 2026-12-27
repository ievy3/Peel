# Game frontend

`peel` runs a game and draws the pause menu. `test-device/play-card/build.sh` copies these files and compiles `peel.c`, which includes the others and the menu headers in [src/menu](../menu/) and the runtime headers in [test-device/play-card](../../test-device/play-card/).

| File | Content |
| --- | --- |
| `peel.c` | core loading, display, input, sound, commands |
| `pmenu.h` | pause menu drawing |
| `peel_options.h` | game mods and OpenGL options |
| `font.h` | small built-in font |

Edit these files directly. The tests in [test-device/play-card](../../test-device/play-card/) read this directory too (`test.sh`, `test-loader.sh` and `test-session-arm.sh`). Some of these tests cut a part out of `peel.c` by its text and fail when it is missing.

## History

Up to v0.2.11 the same files were made during the build, from `front/` in the v0.2.10 source archive and [play-card/front.patch](https://github.com/ievy3/Peel-3DS/blob/v0.2.11/test-device/play-card/front.patch). The [history of that patch](https://github.com/ievy3/Peel-3DS/commits/v0.2.11/test-device/play-card/front.patch) explains older lines. `front/` in the archive stays, and `r22/build.py --check-only` still checks it, but nothing is compiled from it.

## Move a branch that changes front.patch

Apply the patch of that branch to the archive's `front/` and take the result:

```sh
git show <branch>:test-device/play-card/front.patch > /tmp/front.patch
cp -R <extracted v0.2.10 archive>/front /tmp/front
patch --fuzz=0 -p1 -d /tmp/front < /tmp/front.patch
cp /tmp/front/*.[ch] src/frontend/
git rm --ignore-unmatch test-device/play-card/front.patch
```

This gives the files of that branch only. If main has changed `src/frontend/` since, merge the two first.
