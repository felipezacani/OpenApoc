# Renderers

OpenApoc has three renderers. `Framework.Renderers` lists them in order of preference; the
first that starts is used, and the log says which (`Using renderer: ...`) and why any before it
failed. The default is `SDL_GPU:GLES_3_0:GL_2_0`.

| Name | API | Where it runs |
|---|---|---|
| `SDL_GPU` | SDL3's GPU API: Metal on macOS, Vulkan on Linux and Windows | the default; needs a Metal or Vulkan driver |
| `GLES_3_0` | OpenGL ES 3.0 (or desktop OpenGL with the ES 3.0 subset) | Linux and Windows; not on macOS, whose OpenGL lacks it |
| `GL_2_0` | OpenGL 2.0 | everywhere, slowest (one draw call per sprite) |

All three draw the same pictures: `SDL_GPU` matches `GLES_3_0` pixel for pixel in the
conformance suite, and `GL_2_0` differs only in the ways listed in
`tests/render_known_differences.txt` (a few line pixels, index 0, rotation). Since 2026-12-26
`GL_2_0` draws lines through pixel centres as the others do; before, every line (the main menu's
button frames among them) sat half a pixel up and left. On this project's Mac, `SDL_GPU` draws the
busy screens 2.5 to 6 times faster than `GL_2_0` (doc/sdl-gpu-renderer-plan.md, section 8).

## Choosing one

- `--Framework.Renderers=GL_2_0` on the command line for one run, or the same key in the
  settings file to keep it.
- A list falls back in order: `--Framework.Renderers=SDL_GPU:GL_2_0`.

## Troubleshooting

- `No SDL GPU device: ...` in the log: no Metal or Vulkan driver SDL can use (old GPU, missing
  Vulkan loader, a virtual machine). The next renderer in the list is used.
- `The GPU device cannot use the window`, `lacks a texture format`, `takes neither SPIR-V nor
  Metal shaders`: the device is there but unsuitable; the next renderer is used.
- `Present mode: immediate` or `vsync`: `Framework.SwapInterval=0` asks for immediate, 1 (the
  default since 2026-12-26) for vsync. In a window on macOS, Metal is paced by the display either way (the compositor hands
  out drawables at the display's rate).
- Wrong pictures on one machine only: run the conformance suite there (below) and compare it
  with another renderer's.
- `OPENAPOC_GPU_DEBUG=1` in the environment turns on the Vulkan validation layer or Metal's
  checks, and logs the live GPU objects every minute and at shutdown.

## Scaling

The game is laid out for its display size: the window's size, or less with
`Framework.Screen.ScaleX`/`ScaleY` (percent) or `AutoScale`, and at least 640x480 (a smaller
size grows to that, keeping its shape). `SDL_GPU`
draws the frame at that size and scales it into the window when it presents it; the OpenGL
renderers draw it into a surface of that size and scale it into the window with a linear draw.
These options act on `SDL_GPU` only, all off by default:

- `Framework.Screen.ScaleFilter`: `linear` (the default, as before), `nearest` (whole pixels,
  blocky at sizes that are not whole multiples), `sharp` (sharp bilinear: whole pixels, blended
  only across the window pixel where two meet; crisp without uneven pixel sizes), or `scanlines`
  (sharp, with the lower half of each game pixel row darkened by 40%, like an old monitor; only
  when each row is at least two window pixels high, otherwise sharp). A frame shown at its own
  size always takes whole pixels. The scanline shader is OpenApoc's own.
- `Framework.Screen.IntegerScale=1`: the frame is scaled by the largest whole number that fits
  the window (at least once) and centred, with black bars round it. The mouse follows the shown
  frame.
- `Framework.Screen.HighDPI=1`: the window uses the display's full pixel density (Retina screens).
  The game keeps its size in window points and the frame is scaled up to the pixels, so with
  `nearest` or `sharp` it is sharp instead of blurred by the system's scaling.

With `SDL_GPU` the display can change size while the game runs: the window can be resized (its
size is kept for the next start), and full screen (`Framework.Screen.Mode`) and the scale apply
at once. Each screen's panels take their places again from their form files' alignment (a panel
the game has moved itself keeps its place), and the city and battle maps follow the new size. On
macOS full screen covers the display directly instead of moving to a Space of its own (SDL's
Space change comes later, or not at all for a window started in the background, so the game
could not follow it). The OpenGL renderers keep their first window size: there these settings
apply at the next start.

In the game, More Options (right column) has full screen, the scale (auto, 1x, 1.5x, 2x, 3x:
screen pixels per game pixel), the filter and whole-number scaling, all applied when the screen
closes, and the pixel density, applied at the next start.

For example, pixel-sharp pictures on a Retina Mac: `--Framework.Screen.HighDPI=1
--Framework.Screen.ScaleFilter=sharp`. A 1280x960 window with `ScaleX` and `ScaleY` at 50 shows
the original's 640x480 at twice its size.

## Tests

Off by default, since they need a display (CI runs them under Xvfb with Mesa: llvmpipe for
OpenGL, lavapipe for Vulkan):

- `-DOPENAPOC_GPU_TESTS=ON` registers, with the label `gpu`:
  - `render_conformance_<R>`: about 50 small drawing cases for each renderer in
    `OPENAPOC_GPU_TEST_RENDERERS` (default `GLES_3_0;GL_2_0;SDL_GPU`), written as PNGs;
  - `render_compare_<R>`: each compared with `OPENAPOC_GPU_TEST_REFERENCE` (`GLES_3_0`),
    allowing only the listed known differences.
- `-DOPENAPOC_GPU_SCENE_TESTS=ON` adds the game scenes (`test_render_scenes`: menus, city, base,
  equipment, ufopaedia and the arenas, built from a fresh unseeded game) and their comparison.
- `ctest -L gpu`. The tests run `SDL_GPU` in debug mode and fail on any validation message.
  For the scaled scenes, `SDL_GPU`'s picture (at the display's size) is scaled to the window's
  in the test with a linear draw, as presenting does.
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
