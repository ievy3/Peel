# LCD screen filters

Open **Graphics** in the library or pause menu. Choose a screen filter, then relaunch the game. In the library, press **Y** to switch between global and per-game settings. **X** resets a game setting to its inherited value. In the pause menu, **Y** resets the selected game setting.

| Setting | Choices | Default |
| --- | --- | --- |
| Screen filter | Off, LCD Soft (fine horizontal lines), LCD Classic (pixel grid), LCD RGB (vertical color stripes) | Off |
| Filter strength | 25%, 50%, 75%, 100% | 50% |
| Apply to | Both, Top, Bottom | Both |
| Color correction | Off, On | Off |

Color correction slightly reduces saturation and warms the picture. It works independently of the LCD pattern and follows the same screen selection. Swapping screens moves the effect with the game image. Safe launch disables both effects for that session.

The filter runs after sampling or SGSR in the existing presentation pass. Patterns request 2× output for the combined framebuffer, including when only one screen is filtered. Internal 3D resolution stays independent. Scaling the final image to a physical panel can soften the pattern or introduce moiré. Check both panel sizes, screen fit modes, frame times and bottom-screen reuse on hardware.

The core patch covers the built-in OpenGL ES and Vulkan presentation shaders. This test build includes both. Choose **Graphics → Graphics API → Vulkan** to test Vulkan. With internal resolution set to 1× through 2×, both renderers support **General → Auto scale → Bottom only** and **Both screens**. Check `/data/peel/last.log` for `used=vulkan reason=ok` after launching. Both use the same profile keys and shader generator. The launcher reads the game profile over the global settings.

| Profile key | Accepted values |
| --- | --- |
| `peel_screen_filter` | `off`, `soft`, `classic`, `rgb` |
| `peel_filter_strength` | `25`, `50`, `75`, `100` |
| `peel_filter_screen` | `both`, `top`, `bottom` |
| `peel_color_correction` | `off`, `on` |

## Host checks

From the repository root, set `BASE` to the extracted core source bundle and `OUT` to a new directory. The shader checks use glslangValidator, EGL and Mesa software rendering.

```sh
PEEL_CHECK_ONLY=1 bash test-device/state/build-core.sh "$BASE" "$OUT"
bash test-device/lcd/test-shaders.sh "$OUT/core-src"
g++ -std=c++17 -I"$BASE/mesa/include" test-device/lcd/test-pixels.cpp \
    -l:libEGL.so.1 -l:libGLESv2.so.2 -o "$OUT/test-pixels"
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 "$OUT/test-pixels" \
    "$OUT/core-src/src/video_core/host_shaders/opengl_present.frag"
```

Thanks to [@jolyne6-byte](https://github.com/jolyne6-byte) for suggesting LCD-style filters in [#67](https://github.com/ievy3/Peel-3DS/issues/67).
