# Smooth motion at 60, 120 Hz and above: plan

Written 2026-12-25. Goal: the game runs at the display's refresh rate (60, 120, 144 Hz or any
other), and movement and scrolling look as smooth as the display allows, without new art and
without changing the game's speed or rules. It comes after the SDL3 GPU renderer
([sdl-gpu-renderer-plan.md](sdl-gpu-renderer-plan.md)), which it needs for speed on macOS. It is
an OpenApoc extra ([openapoc-extras.md](openapoc-extras.md)): an option, off by default.

## 1. How the game is timed today

- `Framework::run` (`framework/framework.cpp` 274-335) does, once per frame: process events, **one
  `update()` of the current stage**, one `render()`, then swap. Frames are paced by
  `Framework.TargetFPS` (default 60) and vsync.
- **Everything counts frames, not time.** The city advances 1, 2, 4 or 6 game ticks per update by
  speed setting (`cityview.cpp` 2092-2120). The battle advances 1, 2, 4 or 16 ticks per update
  (`battleview.cpp` 1526-1549). Scrolling moves a fixed distance per update
  (`TileView::applyScrolling`, `tileview.cpp` 272, called from `TileView::update`). Form timers
  and animations count updates.
- So **the frame rate is the game speed.** At `TargetFPS=120` the whole game, scrolling included,
  runs twice as fast. At 30 it runs at half speed. Nobody notices today only because 60 is the
  default and most displays are 60 Hz.

## 2. The approach: fixed-step updates, interpolated drawing

This is the standard way of doing it (often called "fix your timestep"). It is **not** video-style
frame generation, which invents frames from motion estimates and smears pixel art.

1. **Updates stay at exactly 60 a second**, whatever the display does. The loop keeps a time
   accumulator: each frame it runs as many `update()` calls as real time asks for (zero, one or
   more, at most 4 so a slow frame can't snowball), then draws once. Game speed, game rules,
   saves, the headless tests and the e2e harness see no change. It also fixes speed when the frame
   rate drops: a slow machine draws fewer frames but the game no longer slows down.
2. **Drawing happens at the display rate.** It uses vsync at the display's refresh rate, read from
   SDL (`SDL_GetCurrentDisplayMode`), or a `TargetFPS` cap.
3. **Each frame draws the world between the last two updates.** `alpha` is how far real time has
   moved from the last update towards the next one (0 to 1). Every moving thing is drawn at
   `previous + (current - previous) * alpha`. The camera is too, which is what makes scrolling
   smooth.
4. **Art stays as it is.** Animation frames (a walk cycle, an explosion, a vehicle's facing) still
   change on their ticks, as in the original. Only positions are smoothed, so no new art is
   needed.

The cost is that the picture shows the world up to one update (16.7 ms) late. That is the usual
trade, and small next to vsync's own delay. Input is still read every frame; the cursor and UI
are drawn at the display rate with no delay.

## 3. What gets interpolated

| Thing | Today | With interpolation |
|---|---|---|
| Camera (iso and strategy views, city and battle) | `centerPos` moved per update | Previous and current kept, drawn between. The pixel floor in `TileView::getScreenOffset` (`tileview.cpp` 214) is applied after interpolation, so the map still lands on whole pixels |
| Vehicles, units, items, projectiles, doodads, falling map parts, hazards | Drawn at `tileToOffsetScreenCoords(obj->getCenter())` in `citytileview.cpp` and `battletileview.cpp` | One helper gives the interpolated centre; those call sites use it. Shadows follow their owners |
| Projectile trails | Already keep `previousPosition` (`game/state/shared/projectile.h` 105) | Trail end follows the interpolated head |
| Selection brackets, target lines, health bars over units | From object positions | Same helper, so they move with their object |
| Sprite animation frames, facings, palette cycling, UI timers | Per tick or update | Unchanged |
| Static scenery, the base screen, menus, Ufopaedia | Static | Unchanged; drawn at the display rate, so the cursor and hover are smoother |

**Where the previous position comes from.** At the start of each update the views save the camera
position, and each tile object that can move keeps its position from before the update. The
moving kinds are the list above, not scenery, so the cost is a copy per moving object per update.
Saved games don't store it.

**Breaks in motion.** Anything that jumps must not be drawn sliding across the map. It snaps
instead, by setting previous to current, in these cases:
- spawning and removal;
- entering and leaving buildings;
- teleporting;
- vehicles carried or dropped;
- the city switching dimension;
- a battle starting or loading;
- a save loading;
- the camera jumping to a location (a message's "go to", a click on the minimap);
- as a safety net, any move longer than a set distance in one update.

**Draw order.** Objects are drawn in the order of the tile that owns them, and the owning tile
comes from the current state. An interpolated object can sit up to one update's movement away
from that tile, much less than a tile at any speed. The known sorting problems with moving and
large objects (upstream issue #139) are no worse.

**The city map's cached surface.** `CityView` redraws its map surface only after an update
(`drawCity`, `cityview.cpp` 1937). With interpolation it is redrawn every frame while the option
is on.

**Pixel art and sub-pixel motion.** At 1:1 scale a sprite can only move whole screen pixels.
Interpolation spreads those steps evenly over time, and 120 Hz gives twice as many chances to
step, which is where the smoothness comes from. When the picture is scaled up (scale settings,
high-DPI), positions could be placed in output pixels, finer than art pixels. That is a later
option, with the renderer's high-DPI work.

## 4. Options

- `Framework.FrameInterpolation` (off by default): the fixed 60 Hz update with interpolated
  drawing at the display rate. When it's off, the loop runs one update per frame as today.
- `Framework.TargetFPS`: with interpolation on, it caps the drawing rate only (0 = display
  refresh), and no longer changes game speed.
- With interpolation off, `TargetFPS` keeps today's meaning, so nothing changes for anyone who
  hasn't turned it on.

## 5. Tests

- **Simulation untouched:** the headless tests and the e2e campaign runs give the same results
  with the option on and off. Updates are the same calls in the same order; only their timing
  against real time changes.
- **Loop unit test:** a fake clock is fed frame times (8.3 ms, 16.7 ms, 33 ms, stalls) and checked
  for the right number of updates per frame, `alpha`, and the 4-update cap.
- **Interpolation cases in the scene suite** (renderer plan 4.2): scenes drawn at alpha 0, 0.5 and
  1. Alpha 0 and 1 must equal the previous and current update's frames, and 0.5 must place moving
  objects halfway, with static ones unchanged.
- **Snapping:** each break case from section 3 gets a test that the object is drawn at its new
  place on the first frame.
- **Frame pacing on hardware:** frame-time logs at 60 and 120 Hz in the busiest battle and city
  scenes. Smoothness is checked by eye on this Mac's display and on a 120 Hz display if one is
  available.
- **Manual:** the renderer plan's checklist again, with the option on, at 60 and 120 Hz.

## 6. Phases

1. **Loop.** Fixed-step loop with the accumulator, behind the option. Drawing still uses the
   current state only. Gate: the same game speed at 30, 60 and 120 Hz drawing, measured in game
   seconds per real second, and the simulation tests unchanged.
2. **Camera.** Interpolated scrolling in city and battle, iso and strategy. Gate: scene cases,
   snapping on jumps.
3. **Objects.** Interpolated vehicles, units, projectiles and the rest, with the break cases. Gate:
   scene cases and snapping tests; the checklist with the option on.
4. **Display rate.** Read the display refresh, draw at it, and handle moving the window between
   displays with different rates. Gate: 120 Hz frame-time logs within budget (8.3 ms) on this
   Mac in the busiest scenes, with the SDL GPU renderer.

## 7. Risks

| Risk | Guard |
|---|---|
| Something still counts frames and speeds up at 120 Hz | With interpolation on, updates are always 60 a second, so anything driven from `update()` is safe by construction. Search `render()` paths for state changes and timers, since those would now run at the display rate |
| An object slides across the map after a jump | Snap cases in section 3; tests per case; distance safety net |
| Stutter when updates and frames beat against each other (for example 60 updates on a 144 Hz display) | That is what interpolation smooths out; checked in the pacing logs |
| Old GL 2.0 renderer too slow for 120 Hz on the Mac | Needs the SDL GPU renderer; the option still works on GL, at whatever rate it reaches |
| The extra redraw of the city map every frame costs time | Measured in phase 3; the city map is drawn by the batched renderer |

## 8. Results log

### Phase 1 (2026-12-26): loop

- `framework/fixedstep.h`: `FixedStep` turns each frame's real time into a number of updates
  (60 a second, at most 4 in a frame, the rest dropped) and an alpha. One update is 16666666 ns,
  1/60 s rounded down, so that frame times in whole nanoseconds add up to it (at 16666667, two
  120 Hz frames of 8333333 ns never made an update); it runs 2.4 parts per million fast.
- `Framework.FrameInterpolation` (off by default): `Framework::run` reads events once a frame,
  runs `FixedStep`'s updates (stage commands after each), stores the alpha
  (`Framework::frameAlpha()`), then draws. `TargetFPS` caps drawing only; 0 is no cap (it used to
  divide by zero). Off, the loop is as before. The frame-time log also counts updates.
- **Counters advanced while drawing:** eleven animation counters counted draws, not updates: the
  battle's icon animations (healing, low morale, psionics, selection frame, target and waypoint
  icons, focus), the hidden-display bar, the turn-based pause icon, and the city's selection
  frame and alien portal. At 120 Hz they would have run twice as fast. They now advance by
  `Framework::updatesThisFrame()`: the updates run before this frame, always 1 with the option
  off (and in the scene suite), so nothing changes there. The path preview and attack cost
  delays count in `update()` already. Found by searching every `render`/`draw` body for counters.
- `tests/test_fixed_step.cpp`: 60 updates a real second at 30, 60, 120, 144 and 240 Hz; at
  120 Hz updates alternate with draw-only frames at alpha 0.5; two updates a frame at 30 Hz; a
  half-second stall runs four updates and drops the rest; time going backwards adds nothing.
- Gate, the vehicle arena for 1800 frames with `FrameTimeLog`:
  - option on, drawing at 30 Hz: 3599 updates (2 a frame); 60 Hz: 1799 (1 a frame); 120 Hz: 902
    (1 every 2 frames). That is 60 updates a real second each time, so the same game speed.
  - option off at 120 Hz: 1800 updates, 1 a frame, double speed, as before.
  - Normal `ctest` 144/144; the scene suite identical apart from the build version on the main
    menu.

### Phase 2 (2026-12-26): camera

- `TileView` keeps where the last scroll step started (`scrollStart`, `scrolling`). The camera is
  drawn between that and `centerPos` by the frame's alpha (`getDrawnCenter()`), and
  `getScreenOffset()` floors after that, so the map still lands on whole pixels. Mouse picking
  goes through the same offset, so a click hits what is on screen. The strategy view's iso box
  uses the drawn centre too.
- Scrolling (keys, screen edges) slides. So does following a craft, soldier or unit
  (`followCenterTile`, in `CityView::update` and `BattleView::update`), unless the step is longer
  than 8 tiles, which is a jump. Every other `setScreenCenterTile` snaps: messages' "go to", the
  minimap, base and vehicle selection, level changes, touch dragging, and loading.
- `CityView` redraws its cached map surface when the drawn screen offset changes, not only after
  an update; paused and still, it is not redrawn.
- With the option off the alpha is always 1, so the camera is drawn at `centerPos` as before.
- Scene `city_scroll_half` (in the normal suite, both renderers): a jump and a 20-tile follow step
  snap, and a 1-tile follow step slides; one scroll step to the right drawn at alpha 0 is pixel
  for pixel the picture from before it, and at alpha 0.5 the offset is half way. Broken on
  purpose (alpha 1 in place of 0), it fails. The suite is otherwise unchanged; normal `ctest`
  144/144.
- Until phase 3, a followed unit or craft is drawn at its update position while the camera slides,
  so it can shake by up to a step against the map.

### Phase 3 (2026-12-26): objects

- `TileObject::setPosition` remembers the place it was given last and, at the first move of each
  update, where the object was at the end of the update before (`drawnFrom`). `TileMap` counts
  the view's updates (`updateCount`, raised at the top of `CityView::update` and
  `BattleView::update`). `TileObject::getDrawnOffset()` is the step back from its place times
  `1 - alpha`, for an object moved in the latest update; `getDrawnCenter()` adds it to the
  centre. Nothing is copied per update: an object pays only when it moves.
- **Breaks in motion:** an object placed in the map from outside it (spawned, out of a building,
  a new battle or a loaded game) starts where it is; a step over 4 tiles in one update (teleports,
  crafts carried or dropped) is drawn at once; a shadow's drop from a roof to the ground (z) is
  instant, and only its ground position slides. Measured largest steps in one update in the
  arenas: projectiles 0.22 tiles, craft 0.09, falling scenery 0.87, items 0.4, shadows 4 (all of
  it z). City speeds above 1 make steps longer; past 4 tiles they snap, as they jump anyway.
- Drawn with it: every object in the city and battle maps (iso and strategy), craft brackets,
  target lines and strategy icons (city), unit face icons, selection arrows, health bars, focus
  arrows, enemy lines and brackets (battle). Projectile trails move with their head. Agents
  walking in the city and portals are not tile objects and stay at their update place; debug
  overlays too.
- Draw order still comes from the owning tile in the current state; an object is never more than
  one update's movement (well under a tile) from it.
- Scenes `vehicle_arena_half` and `ground_arena_half` (normal suite, both renderers): after one
  update, every object in the map is checked: drawn at alpha 1 it is where it is, at 0 where its
  centre was before the update, at 0.5 half way (16 objects drawn between updates in the vehicle
  arena, 12 in the ground arena, none wrong). The vehicle scene also checks that a 6-tile step and
  a craft newly placed are drawn at once and a short step slides. The picture is drawn at 0.5 and
  matches between renderers. Broken on purpose (alpha in place of `1 - alpha`), both fail.
- Live, option on, both arenas at 120 Hz and uncapped: no errors, 60 updates a second, frames
  8.33 ms on average (the compositor's pace), worst 9.3 ms.

### Phase 4 (2026-12-26): display rate

- `Framework.TargetFPS` defaults to 0, automatic. Without interpolation it means 60, so nothing
  changes (options are saved only when changed, so no settings file carries the old 60). With
  interpolation it means: the refresh rate of the window's display
  (`Framework::displayRefreshRate()`, `SDL_GetCurrentDisplayMode` of `SDL_GetDisplayForWindow`, 60
  if unknown), read every frame so a window moved to a display with another rate follows it; or,
  with `SwapInterval=1`, no timer at all, so vsync alone paces drawing and the two never beat
  against each other. Any other `TargetFPS` caps drawing. The pace is logged when it changes.
- With interpolation, a frame more than one frame late restarts the schedule instead of drawing
  catch-up frames back to back (after a stall or a battle loading); the game speed no longer
  depends on them.
- On this Mac (an external 60 Hz screen mirrored onto the built-in 120 Hz one) SDL reports 60 Hz
  for the window's display, while the compositor shows frames at 120: automatic with
  `SwapInterval=0` draws at 60, with `SwapInterval=1` at 120 (8.33 ms frames, 300 updates per 600
  frames). Documented in `openapoc-extras.md`. Moving the window between displays with different
  rates could not be tried here (the screens are mirrored).
- Gate, work per frame with the SDL GPU renderer at 1280x720 (the size played at), an update in
  every frame (the worst case; at 120 Hz half the frames have none), option on:

  | Scene | Updating, average | Drawing, average (worst) | Total, under 8.3 ms |
  |---|---|---|---|
  | city | 0.51 ms | 1.09 ms (1.59) | yes |
  | city strategy | 0.52 ms | 4.06 ms (5.06) | yes |
  | vehicle arena | 0.17 ms | 0.51 ms (1.05) | yes |
  | ground arena | 0.33 ms | 0.19 ms (0.32) | yes |
  | ground arena strategy | 0.31 ms | 0.18 ms (0.38) | yes |

  The rest of each frame is the present waiting for the compositor.
- Normal `ctest` 144/144; the scene suite unchanged.

### Left for the user

- Smoothness by eye, at 60 and 120 Hz: `--Framework.FrameInterpolation=1
  --Framework.SwapInterval=1` on this Mac. The renderer plan's manual checklist with the option
  on.
- Whether the option should become the default, as the SDL GPU renderer did after its checks.
