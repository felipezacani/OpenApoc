# Graphics and rendering: evaluation for shader filters

Written 2026-12-25 from reading the fork's `framework/` renderers and the game's views, and from
the logs of this Mac's runs. Question asked: can OpenApoc get shader filters (scalers, CRT and the
like) and similar improvements, and what would it take?

**Since then:** the SDL3 GPU renderer was built and became the only one (the OpenGL renderers
were removed on 2026-12-26; [renderers.md](renderers.md)). The renderer descriptions below are
of the code as it was when this was written.

**Short answer: yes.** Every frame already ends in one full-screen copy, which is the natural place
for a filter pass, and both renderers already draw with shaders. Four things shape the work:
- There are two renderers with different shader languages. macOS always gets the older one.
- By default nothing is scaled, so a scaler filter has nothing to do until the picture is scaled up.
- The window knows nothing of high-DPI screens. On a Mac, macOS scales the picture up itself,
  with its own blur.
- The display settings exist only in the Qt launcher and are read once at start.

## 1. How a frame is drawn today

`Framework::run` (`framework/framework.cpp` 300-332), once per frame:
1. Binds the target surface. That is the off-screen `scaleSurface` when the screen is scaled,
   otherwise the window's own framebuffer.
2. Clears it, and lets the current stage draw itself, then the tooltip, then the cursor.
3. When scaled, binds the window and draws `scaleSurface` over it with `drawScaled`, which
   defaults to **linear** filtering (`framework.cpp` 325).
4. Flushes and swaps.

Everything goes through the small `Renderer` interface (`framework/renderer.h`): draw an image
(plain, scaled, rotated or tinted), filled rectangles, rectangles, lines, and bind a surface. The
images are of three kinds (`framework/image.h`):
- **PaletteImage**: 8-bit palette indices. This is the original's art: sprites, tiles, fonts and
  video frames. Index 0 is transparent.
- **RGBImage**: 32-bit colour. Some UI pieces, and anything OpenApoc makes itself.
- **Surface**: something the renderer can draw into (a framebuffer object) and draw again later.

The palette is applied in the fragment shader: an index is looked up in a 256-entry palette
texture. The game changes palettes the way the original does, by swapping the palette (for
example the city's flashing colours in `citytileview.cpp` 42-68 and 578, or each video frame's
own palette). So palette effects already cost nothing, and a filter applied to the finished
picture does not interfere with them.

**Two renderers**, chosen in order from `Framework.Renderers` (default `GLES_3_0:GL_2_0`):

| | `GLES_3_0` (`framework/render/gles30_v2/`, about 1,800 lines) | `GL_2_0` (`framework/render/gl20/`, about 1,150 lines) |
|---|---|---|
| Needs | OpenGL ES 3.0, or desktop OpenGL with `GL_ARB_ES3_compatibility` | OpenGL 2.0 with framebuffer objects (EXT) |
| Shaders | GLSL ES 3.00 (`#version 300 es`) | GLSL 1.10 (`#version 110`) |
| Sprites | Batched: packed into texture-array sprite sheets (`stb_rect_pack`), many sprites per draw call | One draw call and texture bind per sprite |
| Palette lookup | `texelFetch` on integer textures | `texture2D` on a normalised index |
| Who gets it | Windows and Linux with current drivers | **macOS, always**: its OpenGL stops at 4.1 core and has no `GL_ARB_ES3_compatibility`, and the 3.0 context the game asks for fails. This Mac's logs: "Renderer GLES_3_0 failed to init", "Using renderer: OGL2.0 Renderer", context 2.0 |

Every texture samples **nearest**, apart from the final scale-up and RGB images drawn with the
linear scaler. Paletted images cannot be scaled linearly at all (the GL 2.0 renderer logs an
error), because blending indices makes no sense.

**Layers.** The city view draws the map into its own surface on every update
(`cityview.cpp` 1929-1944) and then copies that to the screen under the UI. So the city map is
already a separate layer that a filter could treat apart from the UI. The battle view draws
straight to the screen (`battleview.cpp` 1341). The forms (`forms/`) cache some controls and
text in small surfaces.

**Size and scaling.** The window is made at `Framework.Screen.Width` x `Height`
(1280 x 720 by default). It is not resizable and not high-DPI aware: there is no
`SDL_WINDOW_HIGH_PIXEL_DENSITY`, and the resize event is passed on but nothing changes size. The
game draws at **display size**:
- By default the display size equals the window size, and the 640 x 480 era art is drawn 1:1. A
  bigger window shows more map, not bigger pixels.
- `ScaleX` / `ScaleY` (percent) or `AutoScale` (display width 1280 whatever the window) make the
  display smaller than the window. The frame is then scaled up with linear filtering, which
  softens it even at exact multiples.
- Mouse positions are mapped from window to display coordinates (`framework.cpp` 947-955), so
  the output size can differ from the display size without breaking input.
- These options can only be set in the Qt launcher (`tools/launcher`). The game reads them once
  in `displayInitialise`, and its own option screens have no display settings.

On a Retina Mac the operating system scales the 1280 x 720 window to the screen's 2x pixels
itself, smoothly, so the pixel art is a little soft there today whatever the game does.

**Screenshots.** PrintScreen reads back the window's framebuffer after the final copy
(`framework.cpp` 409-432). A filter's result therefore shows up in the game's own screenshots,
which is the way to check filters on this Mac (screen capture of the window comes out black).

## 2. What that means for filters

- **There is one hook, and it is cheap.** A filter is one more full-screen pass where step 3
  above already copies the frame: a quad of the output size whose fragment shader reads the game
  frame. Even a multi-pass upscaler at 2560 x 1440 is a small cost next to drawing the map, on
  any GPU from the last ten years.
- **A scaler needs scaling.** With the default 1:1 drawing there is nothing to upscale. Pixel-art
  scalers (sharp bilinear, xBR, ScaleFX, HQx-style) only help when the display is smaller than
  the output: on purpose (scale 50% = 2x), with auto-scale on a big screen, or through high-DPI
  output on a Retina screen. Effects that do not scale (scanlines at 1:1, colour grading) work at
  any size.
- **Two shader dialects.** A filter has to compile as GLSL 1.10 for the GL 2.0 renderer (macOS)
  and as GLSL ES 3.00 for the ES 3.0 one. That can be one source behind a few lines of macros
  (`texture2D` / `texture`, `gl_FragColor` / an output variable, `varying` / `in`), as RetroArch's
  GLSL shaders do. GLSL 1.10 has no integer textures and no `textureSize`, so sizes must be
  passed as uniforms. That is the usual convention anyway (source size, output size, frame
  count).
- **The UI is filtered too.** UI and map share the frame. That is right for scalers and CRT
  looks, and it matches how such filters are used for other games. A map-only effect is possible
  in the city (its surface) and would need the battle view to draw into a surface first.
- **Fidelity.** All of this is an OpenApoc extra: an option, off by default, documented in
  [openapoc-extras.md](openapoc-extras.md). The default picture stays the original's.

## 3. The improvements, one by one

| Improvement | What it is | Fit | Size |
|---|---|---|---|
| **Final-pass filter choice** | Replace the hard-wired linear copy with a choice: nearest, linear (today's), sharp bilinear (integer prescale, then linear) | Direct: one shader per renderer at the existing hook | Small |
| **Always draw off-screen** | Draw every frame into an off-screen surface, even unscaled, so the final pass can always run a filter | Already done whenever scaling is on | Small |
| **High-DPI output** | Create the window with `SDL_WINDOW_HIGH_PIXEL_DENSITY` and make the final pass fill the real pixel size, so a Retina Mac gets crisp 2x pixels instead of the system's blur | Mouse mapping exists; the default framebuffer's size must become the pixel size, separate from the window size | Small to medium |
| **Integer scale and letterbox** | Scale by whole multiples with borders, keeping square pixels | In the final pass | Small |
| **Shader presets from files** | Load filters from `data/shaders/` (single pass first), with the usual uniforms, so scanlines, CRT, xBR or ScaleFX can be added without rebuilding | Needs shader loading and a per-renderer compile; multi-pass needs a chain of intermediate surfaces, which both renderers can make | Medium |
| **Colour options** | Gamma, brightness, saturation, colour-blind palettes | Two ways: change the palette texture when it is uploaded (free, both renderers, but misses RGB images), or a final-pass colour shader (covers everything) | Small |
| **In-game display options** | Resolution, scale, filter in the game's own options; today only the launcher has them | Needs a display restart in place (window, renderer, surfaces), or "takes effect after restart" | Medium |
| **Map-only effects** | Effects on the map but not the UI | The city is ready (its surface); the battle view would draw into a surface first | Small (city) to medium (battle) |
| **Zoom** (upstream #941) | Bigger or smaller map pixels, apart from the UI | Draw the map into a surface at its own scale and scale it with a filter; mouse picking in the tile views must scale too | Medium to large |
| **Lighting, bloom, shadows** | Glow on explosions and shots, light around fires, day and night | The original's art carries no light or emissive data; it would have to be invented per sprite, and it changes the look the fork tries to keep | Large, and questionable |

## 4. Risks

- **macOS and OpenGL.** Apple deprecated OpenGL in 2018. It still works and the fork runs on it,
  but only the GL 2.0 renderer, without sprite batching. Two ways out, neither needed for
  filters: a desktop OpenGL 3.3 or 4.1 core renderer (the ES 3.0 renderer's design with desktop
  GLSL), or SDL3's GPU API (Metal, Vulkan, Direct3D 12; shaders compiled per back end), which is
  a rewrite of both renderers. On Windows, which you may move to, the ES 3.0 renderer is the one
  that runs, so filters must be checked on both.
- **GL 2.0 performance.** One draw call per sprite is the renderer's real cost. A filter adds only
  a constant full-screen pass, but a very large display (4K at 1:1) would show the GL 2.0
  renderer's limits before any filter does. It is worth measuring frame times on a busy battle
  before and after.
- **Third-party shaders and licences.** OpenApoc is GPL 3. Shaders under MIT, BSD, public domain
  or "GPL 2 or later" can be shipped. GPL 2 only and non-commercial licences cannot. Each file
  in the libretro collections carries its own licence, so check them one by one.
- **Testing.** The headless tests run with no window and no OpenGL, so filters cannot be
  unit-tested the usual way. What can be: the shader source compiling in both dialects, at
  start-up with a clear log message and a fall-back to the plain copy; and screenshots through
  the game's PrintScreen, which reads the filtered frame.

## 5. Recommended order

> **Decided 2026-12-25:** the SDL3 GPU renderer comes first, so that the steps below are
> written once, for it. Plan: [sdl-gpu-renderer-plan.md](sdl-gpu-renderer-plan.md).
> The order below was the first proposal, kept for reference.

1. **Presentation pass** (small). The final copy becomes a `Renderer::present` step in both
   renderers, with nearest / linear / sharp bilinear and integer scaling, behind
   `Framework.Screen.Filter`. Always draw off-screen. Measure the frame time.
2. **High-DPI** (small to medium). Crisp output on Retina screens: the most visible gain on this
   Mac, and it gives the scalers something to do at the default settings.
3. **Shader presets** (medium). Single-pass GLSL files with a small shim for the two dialects.
   Ship a handful whose licences allow it (a scanline filter, a CRT filter, an xBR-type scaler),
   then multi-pass chains.
4. **In-game display options** (medium). Resolution, scale and filter, so the launcher is not
   needed.
5. **Later, separately:** a desktop core-profile renderer for macOS, zoom, map-only effects.

Where these stand (2026-12-26): 1, 2 and 4 are done on `SDL_GPU`, the only renderer now
([renderers.md](renderers.md)); so is zoom. Of 3, the built-in filters are `sharp`,
`scanlines`, `crt` and `scale2x`, all the fork's own shaders (Scale2x written from its
published rules, so no licence is needed); no third-party shader is shipped and presets are not
loaded from files. An xBR-type scaler was left out: the usual implementations carry licences
that would need checking file by file, and Scale2x already rounds the pixel art's edges.
Map-only effects are not done: no particular effect was asked for, and they would need the city
and battle maps drawn into a surface of their own on every frame (today only a zoomed map is,
through `TileView::renderZoomed`).

Steps 1 and 2 touch only `framework/` (the renderers and `Framework::run` / `displayInitialise`)
and need no game-state change. They are good upstream candidates, since upstream has no work on
shaders or filters; scaling and zoom requests are gathered under #941.
