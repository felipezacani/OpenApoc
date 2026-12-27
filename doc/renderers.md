# Renderers

OpenApoc draws with one renderer, `SDL_GPU`: SDL3's GPU API, Metal on macOS and Vulkan on
Linux and Windows (its shaders are SPIR-V and Metal only). It needs a GPU driver SDL can use; without one the game logs
`No functional renderer found` and stops. The log says which driver is used (`Using renderer:
SDL_GPU Renderer (metal)`).

The OpenGL renderers (`GLES_3_0`, `GL_2_0`) were removed on 2026-12-26. `SDL_GPU` was built to
draw their pictures pixel for pixel (doc/sdl-gpu-renderer-plan.md), and on this project's Mac it
drew the busy screens 2.5 to 6 times faster than `GL_2_0`. `Framework.Renderers` still exists and
defaults to `SDL_GPU`; a settings file that lists the old names gets `SDL_GPU` once they are
skipped, as long as it is in the list.

## Troubleshooting

- `No SDL GPU device: ...` in the log: no Metal or Vulkan driver SDL can use (old
  GPU, missing Vulkan loader, a virtual machine).
- `The GPU device cannot use the window`, `lacks a texture format`, `takes neither SPIR-V nor
  Metal shaders`: the device is there but unsuitable.
- `Present mode: immediate` or `vsync`: `Framework.SwapInterval=0` asks for immediate, 1 (the
  default since 2026-12-26) for vsync. In a window on macOS, Metal is paced by the display either way (the compositor hands
  out drawables at the display's rate).
- Wrong pictures on one machine only: run the conformance suite there (below) and compare its
  pictures with another machine's (`test_render_compare`).
- `OPENAPOC_GPU_DEBUG=1` in the environment turns on the Vulkan validation layer or Metal's
  checks, and logs the live GPU objects every minute and at shutdown.

## Scaling

The game is laid out for its display size: the window's size, or less with
`Framework.Screen.ScaleX`/`ScaleY` (percent) or `AutoScale`, and at least 640x480 (a smaller
size grows to that, keeping its shape). The frame is drawn at that size and scaled into the
window when it is presented. These options are all off by default:

- `Framework.Screen.ScaleFilter`: `linear` (the default, as before), `nearest` (whole pixels,
  blocky at sizes that are not whole multiples), `sharp` (sharp bilinear: whole pixels, blended
  only across the window pixel where two meet; crisp without uneven pixel sizes), `scanlines`
  (sharp, with the lower half of each game pixel row darkened by 40%, like an old monitor; only
  when each row is at least two window pixels high, otherwise sharp), `crt` (each row drawn as a
  beam, soft from side to side, brightest in its middle and wider where the picture is brighter,
  so bright rows glow into the gaps; the two nearest rows add up in linear light and the screen's
  edges are a little darker; needs rows three window pixels high, and is `scanlines` at two. A
  first version had an aperture grille of red, green and blue window pixel columns, which looked
  like a low-resolution LCD rather than a tube, so it was dropped) or `scale2x` (the frame doubled by the published
  Scale2x rules, which round the stair-step edges of pixel art: a quarter of a pixel takes a
  neighbour's colour where the two neighbours meeting at its corner match and the two across
  from them differ; at twice the size or more, otherwise sharp). A frame shown at its own size
  always takes whole pixels. These shaders are OpenApoc's own; Scale2x is a published algorithm,
  written here from its rules, not from another project's code.
- `Framework.Screen.IntegerScale=1`: the frame is scaled by the largest whole number that fits
  the window (at least once) and centred, with black bars round it. The mouse follows the shown
  frame.
- `Framework.Screen.HighDPI=1`: the window uses the display's full pixel density (Retina screens).
  The game keeps its size in window points and the frame is scaled up to the pixels, so with
  `nearest` or `sharp` it is sharp instead of blurred by the system's scaling.

The display can change size while the game runs: the window can be resized (its
size is kept for the next start), and full screen (`Framework.Screen.Mode`) and the scale apply
at once. Each screen's panels take their places again from their form files' alignment (a panel
the game has moved itself keeps its place), and the city and battle maps follow the new size. On
macOS full screen covers the display directly instead of moving to a Space of its own (SDL's
Space change comes later, or not at all for a window started in the background, so the game
could not follow it).

In the game, the Display page of More Options has full screen, the scale (auto, 1x, 1.5x, 2x,
3x: screen pixels per game pixel), the filter and whole-number scaling, applied when the screen
closes, and the pixel density, smooth motion (`Framework.FrameInterpolation`) and vertical sync
(`Framework.SwapInterval`), applied at the next start.

For example, pixel-sharp pictures on a Retina Mac: `--Framework.Screen.HighDPI=1
--Framework.Screen.ScaleFilter=sharp`. A 1280x960 window with `ScaleX` and `ScaleY` at 50 shows
the original's 640x480 at twice its size.

## Tests

Off by default, since they need a display (CI runs them under Xvfb with Mesa's lavapipe):

- `-DOPENAPOC_GPU_TESTS=ON` registers `render_conformance` (label `gpu`): about 50 small drawing
  cases, written as PNGs.
- `-DOPENAPOC_GPU_SCENE_TESTS=ON` adds `render_scenes` and `render_scenes_scaled`
  (`test_render_scenes`: menus, city, base, equipment, ufopaedia, the arenas and the zoom, built
  from a fresh unseeded game).
- `ctest -L gpu`. The tests run in debug mode and fail on any validation message. Their pictures
  are checked by eye; `test_render_compare <folder> <folder>` diffs two runs (for example two
  builds).
- `test_present_area` (no display needed, always registered) checks where the frame is shown
  with and without `IntegerScale`.
- `test_render_scenes --Scenes.Frames=N` times each scene (update, draw, present);
  `--Scenes.Soak=1` and `--Scenes.Repeat=N` make soak runs (a city at top speed for game days,
  battles restarted in one process).

## Shaders

`SDL_GPU`'s shaders are Vulkan GLSL in `framework/render/sdlgpu/shaders/`. Their compiled forms
(SPIR-V for Vulkan, Metal source for macOS) are headers in
`framework/render/sdlgpu/shaders_compiled/`, committed so the build needs no shader tools. After
changing a shader:

```sh
SHADERCROSS=/path/to/shadercross tools/shaders/compile_shaders.sh
```

It needs `glslangValidator`, `spirv-val` and SDL_shadercross, and checks each shader as it goes.
