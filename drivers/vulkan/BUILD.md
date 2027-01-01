# Vulkan core and driver helper (experimental)

The Vulkan renderer is a core of its own, `runtime/azahar_vulkan_libretro.so`.
Both renderer cores include LCD filters and select fixed or automatic scaling at startup.

The [Vulkan patches](../../patches/vulkan/) start with `core-0300-vulkan.patch`, which applies to the [core patch series](../../patches/core/README.md) including LCD filters.
The Vulkan texture binding path skips depth conversion for unused secondary texture units when the last combiner replaces both color and alpha with vertex color. It binds the same fallback image and sampler as a disabled unit so descriptor reuse follows the effective bindings.

The shared scaling patch, `auto-scale.patch`, `scanout-submit.patch`, `stream-watches.patch`, `kept-vertices.patch`, `null-texture.patch`, `pipeline-wait.patch`, `clip-distance.patch`, `command-memory.patch`, `left-over-bindings.patch`, `loop-first.patch`, `shader-inputs.patch`, `vert-plus.patch`, `light-bounds.patch`, `present-overlap.patch`, `image-blocks.patch` and `image-handoff.patch` follow in that order.
After them comes `16-romfs-reads.patch` of the [OpenGL series](../../patches/core/opengl/), unchanged. Threads that read game files at the same time share its cache safely.
The stream buffer keeps one range per submission until it wraps. A new range waits for the previous use only when its submission is still pending.

Where the driver does not take the emulated memory as a buffer, `kept-vertices.patch` keeps copies of vertex and index data in a 4 MB buffer from draw to draw.
A copy holds while the page stamps of its data stand still (`MemorySystem::VertexCacheStamp`, counted with PEEL_GL_VERTEX_CACHE=1, which run-peel sets for both renderers).
The lowest and highest index are kept as well, so the indices are not read again. A full buffer is replaced, and freed when the GPU is done with it.
Data the game keeps rewriting, streams under 192 bytes and streams over 256 KB are copied for each draw as before.
PEEL_VK_KEPT_CHECK=1 compares every use with the emulated memory. The log line "Vertex and index data kept" gives the number of wrong ones.

`null-texture.patch` stops using null descriptors with ARM's driver. The driver offers them, but a shader that reads one makes the GPU fault and the device is lost.
A game does that when it leaves a texture unit off that its combiners read. Such a unit gets an empty image, as with OpenGL.
The patch also leaves the feature off when the device is created: with it on, the driver's shader compiler crashes on some shader pairs.

`pipeline-wait.patch` keeps a state load from waiting for every stored pipeline, twice, when the driver's cache does not match, as after an update.
The renderer that goes leaves out the builds it has not started. The new one waits for builds of older caches before it queues its own, not after.
Draws still wait for the pipelines they need, so nothing is missing from the picture.

`clip-distance.patch` leaves the ClipDistance attribute out of the shaders on a Mali. The GPU has no such clipping, and Arm's driver does not offer it.
MaliSX2 does, with a discard in every fragment shader, so the GPU can no longer skip hidden fragments early. The depth range still clips at z <= 0.

`command-memory.patch` resets a command buffer as soon as the GPU is done with it, not when its turn comes again. Until then it keeps the driver's memory of its last use, about 50 MiB in all with MaliSX2.

Three patches shorten the stops at the first visit to a scene, when the driver compiles its shaders (#107). No draw is left out for them.
`left-over-bindings.patch` clears the vertex bindings that an earlier draw left in the pipeline key. They made second pipelines of the very same.
`loop-first.patch` gives a new fragment shader for several lights a form with one loop over the lights first. It compiles in about a third of the time and gives the same colors, but takes the GPU longer.
The usual form is built behind the game by one thread of low priority and takes over between two images. Builds that would compile the same shader at the same time follow one another.
`shader-inputs.patch` lets every fragment shader read all values of the vertex shader in a branch that is never taken. Arm's driver compiles a vertex shader again for each new set of values that is read.
PEEL_VK_LOOP_FS=0 and PEEL_VK_FS_KEEP=0 turn the last two off. PEEL_VK_URGENT=1 to 4 sets the threads for the pipelines that a draw waits for.

`vert-plus.patch` brings 4:3 Vert+ (PEEL_VERT_PLUS=auto or on) to this renderer. The detection of 3D scenes and overlays is the one of the OpenGL core.
Its shaders are kept in `shaders/vulkan-vert`, apart from `shaders/vulkan`. With the setting off, shaders and files stay as they were. A draw with perspective is not counted on to cover its viewport while the setting is on, because the vertex stage moves it after that check.

`light-bounds.patch` passes over a light at the pixels that are too far away from it or outside of its cone, as the OpenGL core does. Its distance and spot tables are zero there, so the colors stay the same. PEEL_VK_LIGHT_BOUNDS=0 turns it off. The stored fragment shaders are made again once.
`present-overlap.patch` lets a Mali begin with the vertices of the next image while it still draws this one. The copy for the display used to hold back everything after it.
`image-blocks.patch` takes memory for images in blocks of 16 MiB. They used to grow up to 128 MiB, mostly unused.
`image-handoff.patch` lets the decoder thread go on with the next commands while the worker still submits an image, also with automatic frame skip on (the default). `scanout-submit.patch` allowed that only with it off, because the decoder can then be one image further behind. A lock now keeps the two threads apart.

`state/build-core.sh` builds the Vulkan core in a copy of the tree
with ENABLE_VULKAN=ON. Every other option is the same as for the OpenGL core.

## How a picture gets to the panels

The frontend owns the KMS buffers. With PEEL_VK_DIRECT=1 it makes dumb buffers
and no EGL or GL context. The core finds these functions in the frontend:

- `peel_vk_scanout_acquire_v2`, `peel_vk_scanout_submit_v2`: a buffer to copy the
  finished frame into, and the fence that says when the copy is done.
- `peel_vk_overlay_v1`: notices and the in-frame FPS fallback, written on the GPU.
- `peel_vk_failed_v1`: Vulkan cannot start. The frontend ends with an error so
  that run-peel can start the game on OpenGL.

PEEL_VK_DECODER=1 decodes and draws the previous frame on its own thread while
the game runs the next one. run-peel sets both.

For a single window with fixed scaling and frame skipping off, the decoder can
start the next command list while the Vulkan worker submits a direct scanout
copy. The frontend waits for that submission before exporting its sync fd.
The display still waits for the copy to finish. If export fails, the core waits
for the GPU tick before handing the buffer to the frontend. Other presentation
paths keep the worker wait at the end of the frame.

## Driver

The app package has Arm's driver for the BananaOS 0.8.0 kernel in
runtime/vulkan/g29p1-7.2.7-banana: libmali unchanged, the Khronos loader and a
mali_kbase.ko built for that kernel. This repository has the pins, the licences
and the list of origins (`driver/`), not the binaries. package.py takes those
from build/vulkan-driver and refuses any other file. For a local build, name
their directory in GPU_DRIVER, or leave the driver out. The source archive has the
source of the module and the loader with the build scripts in vulkan-driver/.
Every release with the driver needs that archive next to it (GPL-2.0).

libmali is a Vulkan driver by itself, so Rockchip's GPL libmali-hook and the
wrapper libraries, which only matter for GBM and EGL, are left out.
`vulkan.sh` takes a driver only with a kernel module built for the running kernel:
the one in its folder, or else `/usr/lib/banana/mali/mali_kbase.ko`, which BananaOS
has since 0.8.3 and builds with each of its kernels. That one must be the same
release of Arm's driver (r54p2), because libmali talks to it over a versioned
interface. Without either it uses the driver of an installed EasyPSP (a separate
app) if that one matches, or OpenGL.
panfrost is unloaded for the game and
loaded again afterwards. A watcher does it if the launcher is killed.

### MaliSX2 (test)

`peel_vulkan_driver = malisx2` replaces libmali with MaliSX2, an MIT-licensed
Vulkan driver by bmdhacks that runs on the same mali_kbase.ko. `vulkan.sh malisx2`
looks for `runtime/vulkan/malisx2/lib/malisx2.json` and `libvulkan_malisx2.so`.
[malisx2/build.sh](malisx2/build.sh) builds the library from the pinned sources with
[Peel's patches](../../patches/malisx2/README.md), and `malisx2/SHA256SUMS` pins it. package.py
takes it from `build/vulkan-driver/malisx2`. The module, the loader and the switch
of the GPU stay those of the folder above. Arm's driver is the default.

Without the files, Vulkan runs on Arm's driver and the game says so. A start
without a picture ends in OpenGL that time and leaves `malisx2-failed`. Later
launches use Vulkan with Arm's driver until the player changes the setting. The
log has `[vulkan-driver] requested=malisx2 reason=ok|missing|failed_before`.

run-peel writes one line to last.log when the player chose Vulkan:
`[renderer] requested=vulkan used=opengl reason=no_driver`. The log of a Vulkan
start without a picture is kept as vulkan.log.

The Vulkan core exports `peel_dynamic_status` and handles fixed, bottom and dual modes.
The shared controller uses internal resolution (1× to 2×) as the ceiling, with a 0.75× floor and 0.25× steps.
The decoder reuses the scheduler's GPU time measurements. Without timestamps it checks
completion of an existing submission without waiting. Shader skips and long gaps discard
the current sample window. Only separate lower targets and upper 3D targets qualify.
The pause menu reports upper / lower scale. Check `peel-scale renderer=vulkan` in last.log
for startup and level changes. A driver failure still uses the OpenGL core with the selected scale mode.
Recording requires OpenGL.

## Borders

The display menu and `/data/peel/background.png` work with Vulkan. The frontend
paints one panel-sized XRGB8888 framebuffer when the selected art changes
(3 MiB at 1024 × 768, excluding pitch padding). The active game rectangle
determines which rows the KMS overlay planes read. Centered play needs two
planes and edge alignment needs one. Full-height modes disable both.
The overlay follows the upper game image on swap and detaches for the menu.

On layout changes the frontend tests the full atomic request with compatible
overlay planes. If none work, both game screens continue with black bars.
From 0.3.1 the FPS counter can share the top border plane. The frontend
alternates between two XRGB strips and updates the active strip in the same
atomic commit as the game. At 1024 × 768, two 77-row strips use 616 KiB
before pitch padding. The game buffers and their source rectangles do not
change. With no space above the game or no compatible plane, the core draws
the counter in the game image. Turning the counter off restores the original
border. Without a margin counter, page flips only change the game buffers. Look for
`Vulkan KMS border fb=` in `last.log` and check the plane rectangles on the
device. Game-buffer screenshots do not include display overlays.
