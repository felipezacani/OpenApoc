# SDL3 GPU renderer: plan

Written 2026-12-25, after the renderer review in [graphics-evaluation.md](graphics-evaluation.md).
Decision: build a renderer on SDL3's GPU API first, before any filter work, so that filters,
high-DPI output and shader presets are written once, for it. This document is the plan for that
renderer only. Filters and the rest come after it (section 9).

**2026-12-26:** the OpenGL renderers (`GLES_3_0`, `GL_2_0`) are removed, with the comparison
tests and `tests/render_known_differences.txt`; `SDL_GPU` is the only renderer
([renderers.md](renderers.md)). What follows is the plan and its results as written at the time.

The one rule above all others: **players must not see any change.** Same picture, same
behaviour, at least the same speed. The work is ordered so that a regression is caught by a test
before anyone has to see it.

## 1. Goal, scope and ground rules

**Goal.** A third renderer, `SDL_GPU`, built on SDL3's GPU API: Metal on macOS, Vulkan on Linux and
Windows. It draws exactly what today's renderers draw, and becomes the default once it has proven
that. The two OpenGL renderers stay, as an automatic fallback.

**In scope:** the renderer, the small framework changes it needs, the test harness that proves it,
a GPU test job in CI, and documentation.

**Not in scope:**
- filters, high-DPI, shader presets, in-game display options (section 9);
- Direct3D 12 (section 7);
- removing the OpenGL renderers;
- any change to game code or to how the game looks.

**Ground rules.**
1. **Safety net first.** The comparison tests are written and pass on today's renderers before the
   new renderer has a single line.
2. **Today's output is the reference.** `SDL_GPU` must match `GLES_3_0`, which is what Linux and
   Windows players get. On macOS it must also match `GL_2_0` wherever `GL_2_0` and `GLES_3_0` agree.
   Where those two already differ, the difference is measured and written down in phase 1, and
   `SDL_GPU` follows `GLES_3_0`.
3. **Opt-in until proven.** `SDL_GPU` is chosen only with `--Framework.Renderers=SDL_GPU` until every
   gate in sections 5 and 6 has passed. Only then does it go first in the default list.
4. **Always a fallback.** If no GPU device can be made (an old GPU, no Vulkan driver, a VM), the game
   starts on OpenGL exactly as today.
5. **Every commit builds and passes** the normal tests and the GPU suite. Work happens on a local
   branch per phase. Each phase is merged to fork master at its gate, not before.
6. **No game code changes.** The `Renderer` interface grows by two small things (section 3.7). The
   game's 300-odd draw calls stay as they are.

## 2. The contract: what today's renderers do

The new renderer has to reproduce all of this. It was read from
`framework/render/gles30_v2/ogles_3_0_renderer_v2.cpp` (GLES), `framework/render/gl20/ogl_2_0_renderer.cpp`
(GL2) and their callers. Each item gets at least one conformance case (section 4.1).

| Area | Behaviour today |
|---|---|
| **Blending** | Always on. Colour: `src.rgb * src.a + dst.rgb * (1 - src.a)`. Alpha: `src.a * src.a + dst.a * dst.a`, from `BlendFuncSeparate(SRC_ALPHA, ONE_MINUS_SRC_ALPHA, SRC_ALPHA, DST_ALPHA)` in both renderers. The alpha rule is unusual and matters for anything drawn into a transparent surface and drawn again (the form controls' cached surfaces). Copy it exactly. |
| **Paletted images** | 8-bit indices, looked up in a 256 x 1 palette texture in the shader. GLES **discards index 0**. GL2 instead blends palette colour 0, which is `(0,0,0,0)`. The two give the same result over alpha 0 or 1. The original's palettes are opaque except index 0. PNG palettes can carry alpha. |
| **Palette changes** | `setPalette` ends the current batch. A palette is uploaded once. The game forces a new upload by clearing `rendererPrivateData` (city day/night palettes, `citytileview.cpp` 1077). A null palette is allowed. |
| **Images** | Never change after their first draw: the lock classes do no re-upload. New pictures, such as video frames and minimaps, are new images. GLES packs images up to 256 x 256 into 4096 x 4096 texture-array sheets with `stb_rect_pack` (R8 integer for paletted, RGBA8 for RGB). Bigger ones are single textures. |
| **Scalers** | `Nearest` for paletted images, always: GLES uses `texelFetch` and GL2 logs an error on `Linear`. `Linear` or `Nearest` for RGB images and surfaces, as asked. `draw()` and `drawTinted()` are `Nearest`. `drawScaled` defaults to `Linear`. |
| **Rotation** | `drawRotated(image, centre, position, angle)` rotates about `centre`. RGB images and surfaces use linear filtering, paletted ones nearest (GLES). GL2 draws no rotated paletted images; it logs "Unsupported image type". The loading screen's spinner uses rotation (`loadingscreen.cpp` 119). |
| **Tint** | Multiplies the image colour, alpha included. |
| **Rectangles** | `drawFilledRect` is one quad. `drawRect` is four filled rectangles growing inwards, with the corner layout described in both renderers. |
| **Lines** | GL lines drawn with `LineWidth(thickness)`. GLES adds `+0.5` to both ends. Lines wider than 1 depend on the driver today: core profiles allow only width 1. |
| **Clear** | Clears the whole current surface to a colour, alpha included. |
| **Surfaces** | RGBA8 render targets. **Their contents last across frames**: the city map's surface is redrawn only when the city updates, and form controls cache text in surfaces for many frames. Drawing a surface that was never drawn into gives undefined contents; GLES logs a warning. |
| **Draw order** | Strictly the order of the calls. GLES batches sprites, and ends the batch before any other kind of draw and on every palette or surface change. |
| **Default surface** | Window size. Framework draws the frame into it, or into `scaleSurface` and then scales that across it with `drawScaled(..., Linear)` (`framework.cpp` 300-332). |
| **Read-back** | `readBack()` of the default surface gives a top-down RGBA image. It is used by the PrintScreen screenshot (`framework.cpp` 409-445). |
| **Threads** | Images and palettes may be destroyed on any thread: GL objects go into a locked list and are deleted on the render thread at the next `flush`. Images can outlive the renderer: `renderer_dead` makes their destructors do nothing. |
| **Frame** | `flush()`, `newFrame()` (GLES logs its batch statistics there), then `SDL_GL_SwapWindow` in the framework. `SwapInterval` sets vsync. `TargetFPS` limits frames in the framework. |

## 3. Design

### 3.1 Files

- `framework/render/sdlgpu/sdlgpu_renderer.cpp`: the renderer.
- `framework/render/sdlgpu/shaders/*.vert|*.frag`: shader sources, Vulkan GLSL 450.
- `framework/render/sdlgpu/shaders_compiled/*.h`: compiled shaders, generated and committed.
- `tools/shaders/compile_shaders.sh`: regenerates them with pinned tool versions.
- `framework/renderer_interface.h`: factory changes (3.7).
- `framework/framework.cpp`: window and renderer start-up, and present (3.7).

### 3.2 Device and window

- `SDL_CreateGPUDevice(SPIRV | MSL, debug, nullptr)`. Debug mode turns on the Vulkan validation
  layer or Metal's checks. It is on in `DEBUG_RENDERER` builds and in the GPU test job. SDL picks
  Metal or Vulkan by itself; `SDL_HINT_GPU_DRIVER` can force one for tests.
- The window is created **without** `SDL_WINDOW_OPENGL` and claimed with
  `SDL_ClaimWindowForGPUDevice`.
- **Checked on this Mac (2026-12-25 spike):**
  - SDL 3.4.20 offers Metal and Vulkan; Metal is picked.
  - Claiming works on a window with or without the OpenGL flag.
  - R8 unorm texture arrays can be sampled; RGBA8 can be a render target.
  - **Integer formats (R8 uint) can't be sampled.** SDL refuses a texture with both an integer
    format and sampler use (an assertion), even though `SDL_GPUTextureSupportsFormat` says yes. So
    paletted pages are R8 unorm (3.4).
  - The swapchain is B8G8R8A8, with vsync and immediate present (no mailbox).
  - **Once a window has been claimed, no OpenGL context can be made on it, even after it is
    released.** So the fallback to OpenGL has to destroy the window and make a new one with the
    OpenGL flag (3.7).
- Present mode: `SwapInterval` 0 → immediate if supported, otherwise vsync. Any other value →
  vsync. Two frames in flight, SDL's default.
- Nothing in the renderer assumes 60 frames a second. Smooth motion
  ([frame-interpolation-plan.md](frame-interpolation-plan.md)) will draw at the display's rate
  (120 Hz and above), so frame pacing is checked at 120 Hz too (4.6).

### 3.3 Frame structure

- The **default surface is an off-screen RGBA8 texture** of the window size (the "back buffer").
  Everything draws into it. At the end of the frame a present pass draws it onto the swapchain
  texture with a full-screen triangle.
- Why a back buffer:
  - the default surface works like every other surface, with no Y-flip and the same blending;
  - screenshots read the same RGBA texture;
  - the present pass is where filters go later (section 9);
  - when the window is minimised and there is no swapchain texture, the frame is still drawn and
    only the present is skipped.
- **Two command buffers per frame.** The upload buffer holds one copy pass with every texture
  upload and all the frame's vertex and instance data. The draw buffer holds the render passes.
  - The upload buffer is submitted first, so everything a draw uses is on the GPU before the draw
    runs.
  - This is safe because images never change after their first upload (section 2).
  - It means a render pass never has to be broken off for an upload. That matters on Apple's
    tile-based GPUs, where restarting a pass costs memory bandwidth.
- The swapchain texture is acquired only at present time, so the CPU doesn't wait on the GPU while
  the game draws.

### 3.4 Drawing and batching

- **One ordered draw list.** Each call adds a draw, or extends the last one when it is compatible:
  same pipeline, same texture or sheet page, same palette, same target. Nothing is ever reordered.
- Pipelines (all with the blend state from section 2):
  - sprite: instanced quads from sheet pages, paletted or RGB;
  - textured: one quad with rotation, paletted, RGB or surface, nearest or linear;
  - coloured: rectangles and lines;
  - present.
- **Render passes.**
  - A pass starts at the first draw after `setSurface` or `clear`, and ends at the next surface
    change, `clear`, read-back or present.
  - The load operation is:
    - `LOAD` for a surface that already has contents;
    - `CLEAR` to `(0,0,0,0)` for a surface drawn into for the first time, which also makes
      "undefined contents" predictable;
    - `CLEAR` with the colour asked for on `clear()`.
  - The store operation is always `STORE`, because surface contents must last (section 2).
- **Textures.**
  - Sheet pages: 4096 x 4096 two-dimensional arrays, packed with the same `stb_rect_pack` rules and
    limits as GLES. Paletted pages are R8 unorm, read with `texelFetch` (the GLES path, ported
    line for line); the shader turns the value back into the index with
    `uint(round(v * 255.0))`, which is exact for every index because unorm stores n / 255. RGBA8
    pages hold RGB images.
  - Palettes: 256 x 1 RGBA8.
  - Images over 256 x 256: their own texture.
  - Surfaces: RGBA8 with colour-target and sampler use.
- **Shader maths is ported 1:1** from the GLES shaders: the same coordinate formulas, the same
  `texelFetch` maths, the same discard of index 0. Exact matching depends on this. The only change
  is the Y-flip, which SDL's GPU API doesn't need.
- **Lines.**
  - Thickness 1: SDL's line-list primitive, which is closest to a GL line.
  - Thicker: a quad of that width along the line. That is what a wide GL line draws where the
    driver supports wide lines; where it doesn't (core profiles, so this Mac on GL2), wide lines are
    drawn 1 pixel wide today.
  - The cases will show the remaining differences. The only lines in the game are the city
    strategy view's target lines and debug overlays.

### 3.5 Streaming data and read-back

- Vertex and instance data goes into per-frame transfer-buffer chunks (4 MiB, more chunks as
  needed), mapped with `cycle = true` so data still in use by the GPU is never overwritten.
- Each draw records its chunk and offset. The copy commands go into the upload command buffer.
- `readBack()`:
  1. submits both command buffers;
  2. downloads the texture into a transfer buffer;
  3. waits on a fence;
  4. returns a top-down `RGBImage`.
  
  Only screenshots and tests use it, so blocking is fine.

### 3.6 Resource lifetime

- Every GPU object hangs off `rendererPrivateData`, as today.
- Destructors put the object on a locked release list. The render thread releases them at the next
  present. SDL frees a released texture only once the GPU is done with it, but its release
  functions don't say they are thread-safe, so they are only called on the render thread.
- `renderer_dead` works as in the GL renderers: after the device is gone, destructors do nothing.
- The renderer also keeps a registry of every GPU object it has made (textures, buffers, transfer
  buffers, samplers, pipelines). At destruction it waits for the GPU and releases all that are
  still alive, including those of images that outlive the renderer, before it destroys the
  device. The Vulkan validation layer reports every object left alive at device destruction
  (the spike showed it), and those reports fail the CI job.
- Debug builds keep live counts (textures, sheet pages, buffers, transfer chunks) and log them every
  60 seconds and at shutdown, for the soak test (4.7).

### 3.7 Framework changes (phase 2, made before the new renderer exists)

1. `RendererFactory` gains:
   - `bool needsGLContext()`: true for the two GL factories;
   - `create(SDL_Window *)`, because the GPU renderer must claim the window.
2. `Renderer` gains `present()`. The GL renderers call `SDL_GL_SwapWindow` there, moved from
   `Framework::run`. The GPU renderer runs its present pass and submits.
3. `displayInitialise` goes through `Framework.Renderers` in order. For each renderer it:
   1. makes a window with the flags that renderer needs, or reuses the current window if it was
      never claimed and its flags fit;
   2. creates the GL context with today's code, if the renderer needs one;
   3. calls `create`;
   4. on failure, destroys the context and window and goes on to the next renderer.
   
   The window code itself (size, display, fullscreen) is moved into a function, not changed.
4. `displayShutdown` destroys the renderer, then the context if there is one, then the window.

With the default list unchanged (`GLES_3_0:GL_2_0`), behaviour is identical to today. Phase 2's
gate checks that.

### 3.8 Shaders and tools

- **Sources in Vulkan GLSL 450.** It is the same family as the project's existing shaders. It is
  also the language of libretro's "slang" filter presets, which matters for presets later.
- **Compiled offline:**
  - glslang (Homebrew `glslang`, 16.7.0 now) turns GLSL into SPIR-V for Vulkan;
  - SDL_shadercross (zlib licence; built from source at a pinned tag, because it isn't packaged)
    turns SPIR-V into Metal source with the resource numbering SDL's Metal back end expects;
  - `spirv-val` checks the SPIR-V.
- **The output is committed** as C++ headers, so a normal build needs no shader tools on any
  platform. `tools/shaders/compile_shaders.sh` regenerates them.
- The CI GPU job compiles the sources again and fails if they don't compile or validate. It does
  not compare the bytes, because compiler versions can change them harmlessly.
- Every shader file records its source, the tool versions used, and that it is our own work.

### 3.9 Build

- CMake option `OPENAPOC_SDL_GPU`, default `ON`. It is turned off only for an SDL3 older than 3.2,
  which has no GPU API (CI builds SDL 3.4.22; Homebrew has 3.4.20).
- The `RENDERERS` default stays `GLES_3_0:GL_2_0` until phase 5. Then it becomes
  `SDL_GPU:GLES_3_0:GL_2_0`.

## 4. The safety net

### 4.1 Conformance suite (`tests/test_render_conformance.cpp`)

A program that opens a window with the renderer it is given (`--Framework.Renderers=…`). It runs
a fixed list of cases, each drawing into its own 128 x 128 surface (some into the default surface),
reads each one back, and writes `<case>.png`. Its images are built in code, so no game data is
needed. About 60 cases:

| Group | Cases |
|---|---|
| Paletted | draw at whole and fractional positions; index 0 over transparent, opaque and half-alpha destinations; a palette with alpha; palette swapped between draws and inside a batch; palette re-uploaded after `rendererPrivateData` is cleared; null palette then set |
| RGB | draw; half-alpha pixels over each destination kind; tint with and without alpha |
| Scaling | up and down, nearest and linear, for RGB and surfaces; linear asked for on a paletted image; odd sizes |
| Rotation | 0, 45, 90 and 180 degrees about different centres, for paletted, RGB and surfaces |
| Sizes and batching | an image over 256 (single-texture path); more than 16,384 sprites in one batch; enough distinct images to spill onto a second and third sheet page; mixed packed and unpacked images in one batch |
| Shapes | filled rectangles with alpha; `drawRect` thickness 1 and 3; lines thickness 1, 2 and 5, horizontal, vertical and diagonal, at whole and fractional positions |
| Surfaces | nested bindings three deep; a surface drawn into on two frames (contents kept); a surface drawn without ever being drawn into; a surface drawn onto another surface; clear with alpha; cached text through `forms`-style surfaces |
| Order | sprite, rectangle, sprite, line, sprite in one frame (order kept across batch breaks) |
| Lifetime | images and palettes destroyed on a worker thread during a frame; an image destroyed after the renderer |
| Default surface | the framework's scale pass (`scaleSurface` drawn linear onto the default surface); read-back orientation |

### 4.2 Scene suite (`tests/test_render_scenes.cpp`)

A program that loads the real game data and the minimal CD (CI already downloads it). It creates
stages directly, runs a fixed number of `update()` calls and one `render()` with no frame limiter,
and reads back the frame. The same game state goes into every run: fixed seed, fixed tick count,
and no wall-clock time. The two stages that use the clock are handled separately: videos are
decoded to a fixed frame number, and the city switch screen is not captured.

About 20 scenes:
- main menu;
- loading screen (rotation);
- intro video at frames 1, 100 and 400;
- city at day 1 and at night (palette change);
- city strategy view (lines, flashing palette);
- base screen;
- research;
- Ufopaedia;
- vehicle equip and agent equip screens (their own palettes);
- message box, tooltip and cursor over the city;
- the vehicle combat arena after 200 ticks (explosions, projectiles);
- the ground combat arena after 200 ticks (fire, smoke, units);
- battle strategy view;
- an alien dimension city;
- each scale setting (100%, 75%, 50%, auto) on the city scene.

**Determinism gate:** each scene run twice on the same renderer must give identical files. A
scene that fails this is fixed (for example by pinning the time source) before it counts.

### 4.3 Comparison (`tests/test_render_compare.cpp`)

- Compares two PNG folders case by case.
- **Exact match by default.**
- A case may declare a tolerance in the case list, with a reason:
  - a maximum difference per channel (1 for linear filtering and blended alpha, where GPUs round
    differently);
  - a maximum number of differing pixels (lines).
- It writes a diff image and a summary table, and fails on any case over its tolerance or missing.
- C++ with lodepng (already in `dependencies/`), so `ctest` needs no Python.

### 4.4 Where it runs

- **CI, new job "GPU"** on Ubuntu 24.04:
  - Xvfb, Mesa llvmpipe for `GLES_3_0` and `GL_2_0`, Mesa lavapipe for `SDL_GPU` on Vulkan, and the
    Vulkan validation layer;
  - runs the conformance and scene suites on all three renderers and compares `SDL_GPU` with
    `GLES_3_0`, and `GL_2_0` with `GLES_3_0`, the second only against the recorded list of known
    differences;
  - **any validation-layer message fails the job;**
  - runs on every push, so a later change that breaks the GPU renderer is caught too. The
    existing headless job is unchanged.
  - **As built (phase 1):** CI runs the conformance suite only. The scene suite needs the full CD
    and the extracted mods, which CI's minimal CD lacks, so it runs locally (Mac, and the Linux
    container). Scenes are compared only between renderers on the same platform: a new game comes
    out differently with another C++ library (the first base is in another place), because the
    standard random distributions differ.
- **Locally on the Mac:** both suites on `GL_2_0` and `SDL_GPU` (Metal, with `MTL_DEBUG_LAYER=1`),
  compared the same way. An arm64 Linux container with Mesa runs the CI job's comparison locally,
  including `GLES_3_0`, which this Mac can't run natively.
- `ctest` label `gpu`. It is skipped when no display is available, so the normal `ctest -j3` stays
  as it is.

### 4.5 Known differences between today's renderers

Phase 1 runs both suites on `GL_2_0` and `GLES_3_0` and writes every difference into this document
(section 8), with its cause. Examples expected from reading the code:
- rotated paletted images (missing on GL2);
- index 0 over half-alpha destinations;
- wide lines.

These are the only differences allowed when comparing `SDL_GPU` with `GL_2_0` on the Mac. Where
`SDL_GPU` follows `GLES_3_0` and GL2 was wrong (the spinner), Mac players get a fix, and it is
listed.

### 4.6 Performance

- A debug option, `Framework.FrameTimeLog`, logs CPU frame time (average and 99th percentile)
  every 600 frames. With Metal or Vulkan timestamps it also logs GPU time.
- Measured on:
  - the busiest ground arena, at the original's map size, with smoke and fire;
  - the city at the widest view with traffic;
  - the base screen (a light scene).
- **Gates:**
  - Mac: `SDL_GPU` at least as fast as `GL_2_0` in every scene. A large gain is expected, since GL2
    makes one draw call per sprite.
  - A real Linux or Windows GPU, when one is available: within 5% of `GLES_3_0` or better.
  - lavapipe numbers are not used for this.
  - Also recorded, not a gate yet: whether `SDL_GPU` stays within 8.3 ms (120 frames a second) in
    the busiest scenes on this Mac, with `TargetFPS=120` and `SwapInterval=0`. Smooth motion needs
    that budget. While the game still runs one update per frame, this run plays at double speed.
    That's fine for measuring.
- GPU memory: sheet pages and surfaces logged at shutdown, compared with GLES.

### 4.7 Soak and leaks

Two 30-minute runs on `SDL_GPU`, with resource counts logged every 60 seconds:
- the city at the fastest speed, through two day and night cycles;
- an arena battle restarted repeatedly.

Gate: counts flat after warm-up, no growth in transfer chunks, no validation messages, and memory
use flat in Activity Monitor or `footprint`.

### 4.8 Sanitizers

One local AddressSanitizer + UndefinedBehaviorSanitizer build. It runs both suites and a 10-minute
city run on `SDL_GPU`. Any report fails the phase.

### 4.9 Manual checklist (phase 4, on this Mac; on Windows when available)

- Intro and every video.
- New game.
- City at every speed for one game day.
- Base: build, buy, research, manufacture.
- Interception with explosions.
- One tactical mission, start to finish: smoke, fire, darkness, psionics, the end screen.
- An alien dimension mission.
- Saving and loading.
- Fullscreen, borderless and windowed modes.
- Minimise and restore, mid-battle.
- Moving the window to the other display.
- A screenshot.
- Each scale setting.
- `SwapInterval` 0 and 1.
- Quitting from every stage.
- Starting with `--Framework.Renderers=SDL_GPU:GL_2_0` and with the GPU forced to fail
  (`SDL_HINT_GPU_DRIVER=none`), to see the fallback.

Results are written into section 8.

## 5. Phases

Each phase lists its steps and its gate. A phase is merged to fork master only when its gate has
passed, and the result is recorded in section 8.

### Phase 0: spike and tools (no game change)

1. Spike program in scratch (part done 2026-12-25, see 3.2):
   - render an R8 texture-array sprite with a palette, using the exact blend state, into an
     RGBA8 texture;
   - read it back;
   - present it;
   - on Metal here, and on Vulkan under lavapipe in a Linux container.
2. Install glslang (Homebrew). Build SDL_shadercross at a pinned tag in a tools folder outside the
   repo. Write `tools/shaders/compile_shaders.sh` and check it produces Metal source that SDL
   accepts.
3. Build the Mesa container image used for the local CI-equivalent run.

**Gate:** the spike's read-back image is correct on both Metal and lavapipe, and the tool chain
works from a clean checkout.

### Phase 1: safety net on today's renderers

1. Conformance suite (4.1), comparator (4.3), scene suite (4.2) and the frame-time log (4.6).
2. CI GPU job (4.4), first with `GLES_3_0` and `GL_2_0` only.
3. Record the known `GL_2_0` / `GLES_3_0` differences (4.5) and the baseline performance numbers.

**Gate:**
- both suites deterministic;
- CI GPU job green;
- known differences recorded with causes;
- normal `ctest` unchanged.

### Phase 2: framework seam (no visible change)

1. Factory and `present()` changes, `displayInitialise` / `displayShutdown` (3.7).
2. A stub `SDL_GPU` factory that always fails, to exercise the fallback path (window recreated, GL
   started).

**Gate:**
- both suites give the **same files as before phase 2** on `GLES_3_0` (CI) and `GL_2_0` (Mac);
- normal `ctest` passes;
- the fallback is visible in the log and the game runs;
- a manual launch shows no difference.

### Phase 3: the renderer, area by area

Each step turns its conformance cases green on Metal (Mac) and lavapipe (CI) before the next step
starts. The CI job compares `SDL_GPU` from step 1 on; cases not yet supported are listed as
expected failures and must be cleared by the end of the phase.

1. Device, back buffer, present pass, `clear`, filled rectangles, `drawRect`, read-back.
2. Single-texture draws: RGB, paletted and surface, with tint, both scalers and rotation; palettes
   and palette re-upload; surfaces with kept contents and nested bindings.
3. Sprite sheets and batching (port of the sheet packing), the ordered draw list, the upload
   command buffer and the streaming chunks.
4. Lines.
5. Resource lifetime: release list, `renderer_dead`, live counts.
6. Debug mode and validation clean-up.

**Gate:**
- every conformance case matches `GLES_3_0` within its declared tolerance on lavapipe, and matches
  `GL_2_0` on Metal apart from the recorded known differences;
- no validation messages on either;
- the code is reviewed (`/code-review` at high effort) and its findings fixed.

### Phase 4: the whole game

1. Scene suite on `SDL_GPU` against both references.
2. Performance (4.6), soak (4.7), sanitizers (4.8).
3. Manual checklist (4.9).
4. Fix everything found. Every fix gets a conformance case or scene, so it stays fixed.

**Gate:**
- every scene identical, or within a tolerance explained in section 8;
- performance gates met;
- soak flat;
- sanitizers clean;
- checklist passed.

### Phase 5: default

1. Default list `SDL_GPU:GLES_3_0:GL_2_0`. The log says which back end is in use (Metal or
   Vulkan) and why a fallback happened.
2. Documentation:
   - a new `doc/renderers.md`: the three renderers, how to choose one, fallback, troubleshooting,
     and how to run the GPU suites;
   - README and `doc/README.md` rows;
   - DEVELOPMENT.md: the shader tools.
3. An upstream candidate entry in `doc/upstream-pr-candidates.md`. Upstream PRs are held back as
   usual.
4. **You play a normal session on it before anything is pushed.**

**Gate:** your play session finds nothing; then push.

## 6. Risks

| Risk | What could happen | Guard |
|---|---|---|
| Pixel differences at fractional positions | Sprites a pixel off in places | Shader maths ported 1:1; fractional-position cases; exact comparison |
| Blending rounding | Alpha edges off by 1 | Per-case tolerance of 1, only where blending is tested; scenes still exact or explained |
| Surface contents lost between frames | Blank text or a blank city map | `STORE` always, `LOAD` after the first pass; the two-frame surface case; city and form scenes |
| Draw order changed by batching | UI under the map, cursor under windows | Batches only merge consecutive draws; order case; every scene |
| Uploads and draws out of order | Garbage textures for one frame | Upload command buffer submitted first; images immutable (contract); first-frame cases |
| Thread-unsafe release | Rare crashes on exit or loading | Release only on the render thread; worker-thread case; sanitizer run |
| Fallback broken | Game won't start on old machines | Stub factory in phase 2; forced-failure checklist item; CI runs `GL_2_0` on its own |
| Validation errors hidden on one back end | Works on the Mac, fails on Windows | Vulkan validation in CI (lavapipe); Metal checks locally; Windows checklist when available |
| Shader tools change output | Shaders fail on one back end | Compiled shaders committed; tool versions pinned and recorded; CI re-compiles and validates |
| Present and vsync differences | Tearing, or a different frame rate | `SwapInterval` mapping checked on the checklist; the framework's frame limiter unchanged |
| Minimise and display changes | Crash on minimise or display move | No swapchain texture → present skipped; checklist items |
| Older SDL3 | Build failure | CMake option; GL renderers unaffected |
| Lavapipe isn't real hardware | CI passes, a real GPU differs | Mac Metal runs on real hardware; Windows and Linux hardware checklist before relying on them |
| Review size | Hard to review, bugs slip through | One area per commit, each with its cases; a code review at the phase 3 gate |

## 7. Decisions

**Taken, with reasons:**
- **Vulkan GLSL sources, compiled offline, output committed:** no new tools for players or for
  normal builds, and the same language as future presets.
- **SPIR-V and Metal only for now.** Windows uses Vulkan, and falls back to OpenGL without a Vulkan
  driver. Direct3D 12 (DXIL through the DirectX shader compiler) can be added when there is a
  Windows machine to test on, since it can't be checked from here.
- **`GLES_3_0` is the reference**, and `SDL_GPU` follows it where GL2 differs.
- **The OpenGL renderers stay** as fallback; when to remove them is left for later.

**To confirm before starting:**
- Installing glslang through Homebrew and building SDL_shadercross from source outside the repo
  (phase 0).
- A new CI job (GPU) on the fork's GitHub Actions. It adds a few minutes per push.

## 8. Results log

Filled in as the work goes: known differences (4.5), baseline and final performance numbers,
tolerances granted and why, checklist results, and each phase's gate result with its commit.

### Phase 0 (2026-12-25): passed

- Spike (scratch, not in the repo): a paletted R8 texture-array sprite with the game's blend
  state, drawn into an RGBA8 texture, read back and presented. Metal on this Mac: identical to the
  expected picture. Vulkan on lavapipe in the Linux container: at most 1 off per channel, and the
  validation layer silent once every object was released before the device (3.6).
- Facts found: integer textures can't be sampled (3.2, 3.4); a claimed window can't get an OpenGL
  context (3.2); no mailbox present mode on Metal.
- Tools: glslang 16.7, spirv-tools and spirv-cross from Homebrew; SDL_shadercross built from
  commit 45ffcfb (DXC off) in a tools folder outside the repo. Shaders compiled
  GLSL → SPIR-V → MSL and SDL accepted both.
- Container: Ubuntu 24.04 arm64 with Mesa llvmpipe and lavapipe, Xvfb, the Vulkan validation
  layers, CMake 3.31 and SDL 3.4.22 built from source. It runs `GLES_3_0`, `GL_2_0` and Vulkan.

### Phase 1 (2026-12-25): safety net

**Bugs found in today's renderers and fixed** (commit 4aed6b83):
- `GL_2_0` read-back asked for more rows than the buffer held (wrong height in `glReadPixels`).
- `GLES_3_0` read-back read the window, not the surface asked for.
- `GL_2_0` never restored the previous framebuffer binding after binding a surface.

**Found, not fixed (the GPU renderer must not crash on it):** `GL_2_0` crashes on
`setPalette(nullptr)`. The game never does it, because `Framework::run` sets a palette before the
first frame; the test programs do the same.

**Conformance suite:** 47 cases. Each renderer gives byte-identical pictures run after run.
Tolerances, by kind:
- rounding (1 per channel): tinted images, RGB over opaque and half-alpha destinations, a palette
  with alpha, a mixed batch;
- linear filtering (4 per channel): linear scaling and rotation of RGB images and surfaces, the
  scale pass;
- ties (a number of pixels): draws at exactly half a pixel and uneven nearest scaling, where GPUs
  may pick either neighbour.

**Known differences, `GL_2_0` against `GLES_3_0`** (tests/render_known_differences.txt):
- index 0: GLES discards it, GL2 draws it as colour 0 (transparent black), which changes the
  destination's alpha: `pal_over_half_alpha`, the surface cases drawn over content;
- rotation: GL2 draws no rotated paletted images and no rotated surfaces: `pal_rotated_*`,
  `surface_rotated` (in the game: the loading screen spinner);
- lines: GLES offsets lines by half a pixel, GL2 doesn't, and this Mac's core profile draws wide
  lines 1 pixel wide: `lines_1/2/5`, `draw_order`, and in the scenes the button frames on the main
  menu, the view outline on both strategy maps and the corners of the vehicle equipment slots.

**Scene suite:** 18 scenes at 1280 x 720, plus the main menu and city at 75% scale: main menu,
loading screen, three intro video frames, city (300 updates at the fastest speed), city at
night, the alien dimension, city strategy view, message box over the city, base, research,
Ufopaedia, vehicle and agent equipment, the vehicle and ground arenas, and the battle strategy
view. Byte-identical run after run on the Mac and in the container. Whole frames are compared on
colour only, because the window never shows the default surface's alpha (renderers leave
different alpha there). The intro frames moved from 1/100/400 to 250/400/700, because the first
ones are black. Tooltips and the city switch screen are not captured (both depend on the clock).

**Frame-time baseline**, `GL_2_0` on this Mac (Apple Silicon), 1280 x 720, `SwapInterval=0`, no
frame cap, `Framework.FrameTimeLog=1`, 600-frame windows after the first:
- ground arena: average 1.35-1.46 ms, 99th percentile 3.6-4.0 ms, worst 4.8 ms;
- vehicle arena (city): average 0.15-1.16 ms, 99th percentile 0.35-5.8 ms, worst 6.1 ms (the
  lower numbers are from after the fight, with fewer craft and projectiles).
Both are well inside 8.3 ms, so 120 frames a second already fits on `GL_2_0` here.

**CI:** new workflow `.github/workflows/gpu.yml` (conformance on `GLES_3_0` and `GL_2_0`,
compared against the known differences). Dry run in the container with the workflow's exact
flags and the minimal CD: passed. Making it build on Linux needed two missing includes
(`<memory>` in the serialisation generator, `<algorithm>` in `vehicletype.h`). The fork's last
recorded CI runs (2026-12-07) stopped earlier, at configure, on SDL's X11 dependency (fixed
2026-12-23), and no run is recorded since, so these errors had not been seen.

**Found while building phase 2, fixed after its gate:** `Framework.SwapInterval` had never had an
effect with SDL3. `displayInitialise` called `SDL_GL_SetSwapInterval` before the OpenGL context
existed, and SDL refuses that ("No OpenGL context has been made current"). The driver's default
applied: 0 (no vsync) on this Mac, so `SwapInterval=1` never turned vsync on. It is now set once
the context is current, with a warning if the driver refuses the value. The default (0) behaves
as before here; on a driver whose default is vsync, the default setting now really means no
vsync, as the option says. With `SwapInterval=1` on this Mac, each swap waits for the display;
while the display sleeps that wait is long (under a frame a second: a run that should have
logged its frame times after 600 frames had not reached them after ten minutes), and since the game updates
once per frame, the game crawls too. Measuring vsync pacing at 60 and 120 Hz therefore needs the
display awake (4.6, 4.9).

### Phase 2 (2026-12-25): framework seam

- `RendererFactory::needsGLContext()` and `create(SDL_Window *)`; `Renderer::present()` (the GL
  renderers swap there); `displayInitialise` split into the GL attributes, the window and the
  context, unchanged, and a loop that makes a new window when the next renderer needs other
  window flags or a renderer that is not OpenGL has failed. A stub `SDL_GPU` factory always fails.
- Gate:
  - same pictures as phase 1: conformance 47/47 on `GLES_3_0` and `GL_2_0` in the container and on
    `GL_2_0` here; scenes identical apart from the build version on the main menu;
  - `--Framework.Renderers=SDL_GPU:GL_2_0` logs the failure, makes a new window and runs on
    `GL_2_0` with the same pictures;
  - the game runs both ways (arena runs, frame times as before); normal `ctest` 143/143.
  - Not yet done: the user's own launch.

### Phase 3 (2026-12-25): the renderer

Built in `framework/render/sdlgpu/`: `sdlgpu_renderer.cpp`, the shaders in `shaders/` (Vulkan
GLSL, ported from the GLES renderer line for line, y flipped for SDL GPU's top-down targets) and
their compiled forms in `shaders_compiled/` (SPIR-V and Metal source, as headers), which
`tools/shaders/compile_shaders.sh` regenerates (glslang, spirv-val, SDL_shadercross).

How it came out, where it differs from section 3:
- No `OPENAPOC_SDL_GPU` CMake option: the build already needs SDL 3.2.12 or later, which has the
  GPU API, so the renderer is always built.
- Single quads take their corners and colour as uniforms (no vertex buffer); sprites are
  instanced from a vertex buffer of 44-byte instances, up to 16384 per draw.
- Three frame slots, each with a fence, its staging chunks (16 MiB) and vertex chunks (4 MiB).
  Uploads are recorded into an upload command buffer submitted before the frame's draws.
- Paletted images and sheet pages are `R8_UNORM` (integer formats can't be sampled); the
  shaders turn the value back into an index with `int(round(v * 255))`.
- **Lines are quads.** API lines (Vulkan, Metal) pick different pixels from OpenGL's at the ends
  and along diagonals, and wide lines are not available everywhere. Each line is drawn as the
  parallelogram an OpenGL line covers: widened across its minor axis, its ends moved to where
  OpenGL's diamond-exit rule starts and stops the line (the first pixel is drawn, the last is
  not, unless the end lies outside the pixel's diamond). That matches GLES pixel for pixel in
  every conformance case, at widths 1, 2 and 5, and in the scenes apart from one pixel (below).
  The rules were checked against Mesa's llvmpipe line setup (`lp_setup_line.c`).
- Debug mode: `OPENAPOC_GPU_DEBUG=1` (or a debug build's `DEBUG_RENDERER`) asks SDL for a debug
  device: the Vulkan validation layer or Metal's checks. The GPU tests run in debug mode and fail
  on any `Validation Error` or `VUID-` message, which do not change the exit code. Live textures
  and buffers are logged every 60 s in debug builds and at shutdown.
- Present mode: immediate when `SwapInterval=0` and the device offers it, else vsync; the log
  says which. **In a window on macOS, Metal is paced by the display either way:** CAMetalLayer
  hands out drawables at the compositor's pace, so acquiring the swapchain texture waits (about
  7.8 ms a frame at 120 Hz) even in immediate mode, where `GL_2_0` with `SwapInterval=0` runs
  unpaced. The game is then held to the display's rate (120 frames a second here, above the
  default `TargetFPS` of 60), with steady pacing (99th percentile 9.4 ms). Frame times measured
  through `Framework.FrameTimeLog` are therefore the display's on `SDL_GPU`; the renderer's own
  cost is measured apart from the wait (phase 4).

Bugs the gate found and fixed: empty uploads (blank glyphs are 0 pixels wide; Vulkan forbids
empty copies); 1-pixel lines as API lines (32 pixels off in `lines_1`); 45-degree lines in the
strategy views. A planted leak was reported by the validation layer, so leak checks work.

Tools: `test_render_compare` takes several `--pair` options, so `SDL_GPU` on the Mac is compared
with `GL_2_0` allowing `GL_2_0:GLES_3_0` and `SDL_GPU:GLES_3_0` entries together; it lists every
reason when a case has two, and the "no longer differs" note only covers cases it compared.
`SDL_GPU` is in the default `OPENAPOC_GPU_TEST_RENDERERS`, so the CI job runs it.

Gate:
- Container (lavapipe and llvmpipe, validation on): conformance 47/47 on all three renderers;
  `SDL_GPU` matches `GLES_3_0` with no known differences (three cases inside their declared
  tolerance, as `GL_2_0`). Scenes 18/18 and scaled scenes 2/2; one known difference: where two
  2-pixel 45-degree outline lines meet in the city strategy view, one pixel. The line's end sits
  exactly on a pixel diamond's corner, a tie OpenGL leaves to the implementation. All 15 GPU tests
  pass. No validation messages.
- Mac (Metal, debug device): conformance against `GL_2_0`: 47 cases, 0 failed, 14 known (all
  `GL_2_0`'s own). Scenes against `GL_2_0`: 18 cases, 0 failed, 4 known (`GL_2_0`'s lines). Two
  runs give identical pictures. No error lines in the logs.
- Metal against lavapipe GLES, not part of the gate: five conformance cases differ by rounding
  (`pal_rotated_45` 10 pixels, surface cases by at most 2 levels, `draw_order` by 1), because
  sampling and blending on Apple GPUs round differently from llvmpipe.
- Normal `ctest` 143/143.
- Code review (`/code-review` at high effort), two findings, both fixed and re-checked on both
  platforms: a pending clear whose render pass could not begin was carried to the next surface
  and cleared it; a read-back or frame start whose fence wait failed (device lost) went on as if
  the GPU had finished, returning undefined pixels or reusing staging memory still in use.

### Phase 4 (2026-12-25, in progress): the whole game

**Scenes** (step 1): see phase 3; all 18 scenes on `SDL_GPU` match `GLES_3_0` (lavapipe) apart
from one recorded pixel, and match `GL_2_0` (Metal) apart from `GL_2_0`'s recorded lines.

**Performance** (4.6), this Mac, 1280x720, `SwapInterval=0`. `test_render_scenes` takes
`--Scenes.Frames=N`: after its capture, each scene runs N more frames as the game loop does
(update, draw, present), timing each part. The update is timed apart because screens like the
city redraw only after one. 600 frames each; average (99th percentile) in ms:

| Scene | `GL_2_0` drawing | `SDL_GPU` drawing | Update (both) |
| --- | --- | --- | --- |
| main menu | 0.013 (0.027) | 0.014 (0.026) | 0.00 |
| city | 5.31 (5.74) | 1.03 (1.62) | 0.5 |
| city, strategy view | 15.33 (16.08) | 3.96 (4.91) | 0.5 |
| base screen | 0.098 (0.111) | 0.039 (0.058) | 0.00 |
| vehicle arena | 2.87 (3.16) | 0.48 (0.72) | 0.16 |
| ground arena | 0.82 (1.07) | 0.19 (0.33) | 0.3 (1.4) |
| ground arena, strategy view | 0.74 (0.83) | 0.18 (0.29) | 0.3 (1.4) |

- Gate met: `SDL_GPU` draws at least as fast as `GL_2_0` in every scene, 2.5 to 6 times faster
  in the busy ones. Drawing on `SDL_GPU` is the CPU's recording; the GPU's work is submitted at
  present.
- Presenting: `GL_2_0` 0.2 to 0.7 ms; `SDL_GPU` waits for the display (phase 3 note), so its
  frames take 8.33 ms in all, at 120 Hz.
- The 120 Hz budget (recorded, not a gate): the busiest scene, the city's strategy view, needs
  about 4.5 ms for update and drawing on `SDL_GPU`, inside 8.3 ms; on `GL_2_0` it needs about
  16 ms, which can't hold 60 frames a second.
- The arena runs through the game loop (`Game.Arena`, `Framework.FrameTimeLog`) agree: 0.46 ms
  (ground) and 0.08 ms (vehicle) of work a frame on `SDL_GPU` outside the display wait.

**Sanitizers** (4.8): `build-asan`, AddressSanitizer and UndefinedBehaviorSanitizer, errors fatal.
- Normal `ctest` found one report, outside the renderer: headless runs have no cursor, and
  `Framework::processEvents` called it for every event (game events are queued in headless tests
  too). Fixed; 143/143 clean.
- Conformance and all 18 scenes on `SDL_GPU` (Metal, debug device): clean, with pictures
  identical to the normal build's.
- A 10-minute city run on `SDL_GPU` (72000 frames, an update and a draw each, debug device):
  clean; live objects flat at 68 textures, 3 transfer buffers and 3 vertex buffers from the first
  minute to shutdown.

**Soak** (4.7). `test_render_scenes` takes `--Scenes.Soak=1` (a city at its top speed, turbo when
the game allows it; screens the game opens over the scene closed; queued events handled each
frame, as the game loop does) and `--Scenes.Repeat=N` (the scene list N times in one process,
each with a new game). Memory sampled with `footprint`.
- City, 30 minutes (216000 frames, about 50 game days): no errors; live objects flat (97 to 102
  textures, 3 and 3 buffers); GPU memory flat (312 MB + 55 MB at every sample). It found two
  things:
  - **A crash, in the game:** after losing its last base, the city view crashed in its next
    update (`refreshBaseView` read the cleared `current_base`) before the queued `GameLost` could
    end the game. It happens on every renderer, and upstream has it. Fixed; the scene
    `city_base_lost` keeps it fixed; upstream candidate `pr/city-last-base-lost`.
  - Memory (malloc) growing about 9 MB a minute on both renderers: the harness never handled
    queued events, so 265,000 `FormsEvent`s piled up in 4 minutes (found with `heap`). Fixed in
    the harness; afterwards the city grew 14 MB in 5 minutes of malloc, game state over the game
    days, with GPU memory flat. The rerun was cut to 10 minutes, since the 30-minute run had
    already shown the renderer flat.
- Arena battles restarted 80 times in one process: the live texture count is 100 after every
  battle, but **sprite sheet pages piled up** (2 to 5 paletted pages of 16 MB). Each battle
  loads its images again, and the space of destroyed images was never reused (the packer can't
  free space). The GLES renderer has the same design, in the fork and upstream. Fixed in
  `SDL_GPU`: when no page has room, a page whose images are all gone is emptied and reused
  before a new one is made; what the frame has recorded is submitted first, since the frame's
  uploads run before its draws. After the fix: 3 pages at most, reused, GPU memory flat;
  conformance and scenes identical. GLES is left as it is (it is the reference). `GL_2_0`, which
  has no sheets, kept its GPU memory flat (118 MB) over the same 80 battles.

**Manual checklist** (4.9), the items that need no hands, done:
- `--Framework.Renderers=SDL_GPU:GL_2_0` with the GPU forced to fail (`SDL_GPU_DRIVER=none`):
  the log says why (`No SDL GPU device: SDL_HINT_GPU_DRIVER none unsupported!`) and the game runs
  on `GL_2_0`.
- `SwapInterval=1` on `SDL_GPU`: vsync present mode, 16.65 ms a frame (99th percentile 16.94),
  the same as `GL_2_0` with vsync (16.67). The main display here is an external 60 Hz one,
  mirrored onto the built-in 120 Hz screen; immediate mode had been paced at 120 Hz by the
  compositor. Vsync at 120 Hz needs the 120 Hz screen as the main display.
- Still needs you: intro and videos, a new game, the city at every speed, base work, an
  interception, a tactical mission start to finish, an alien dimension mission, saving and
  loading, the screen modes, minimise and restore mid-battle, moving the window between
  displays, a screenshot, each scale setting, and quitting from every stage.

### Phase 5 (2026-12-26): default

- Your play session on `SDL_GPU` (a new game, the city, combat): "Rendering was perfect." The log
  was clean, with no crash report. It found two game problems outside the renderer, recorded for
  a combat review: brainsuckers seem not to work, and craft twice stopped fighting and stood
  taking fire.
- Default list `SDL_GPU:GLES_3_0:GL_2_0` (`framework/CMakeLists.txt`, `options.cpp`); a run with no
  renderer option uses `SDL_GPU Renderer (metal)`.
- doc/renderers.md; rows in doc/README.md and DEVELOPMENT.md; upstream candidates under
  "Renderers" in upstream-pr-candidates.md.
- Merged to master and pushed; the push runs the GPU CI job for the first time.

## 9. After this plan

In this order:
1. **Smooth motion at 60, 120 Hz and above**: fixed 60 Hz updates with interpolated drawing at the
   display rate. Plan: [frame-interpolation-plan.md](frame-interpolation-plan.md). It is mostly
   framework and tile-view work and runs on every renderer, but reaching 120 Hz on macOS needs
   `SDL_GPU`.
2. Present pass filters: nearest, linear, sharp bilinear, integer scaling.
3. High-DPI output, and sub-pixel placement of moving objects when the picture is scaled up.
4. Shader presets in the slang style from `data/shaders/`, single pass then chains, with licence
   checks.
5. In-game display options, including the smooth-motion option and the frame-rate cap.
6. Direct3D 12, map-only effects and zoom.

Items 2 to 6 are from [graphics-evaluation.md](graphics-evaluation.md) section 5. They are written
for `SDL_GPU` only; the OpenGL renderers keep today's plain copy.
