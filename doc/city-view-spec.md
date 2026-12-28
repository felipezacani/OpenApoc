# City view: vehicle selection brackets and camera follow

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` SHA-1 `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`),
  2026-12-03. Addresses are GOG addresses unless marked v1.0.
- Checked against CD v1.0 with `compare_semantics.py` (recipe 10): the bracket, draw-list, camera
  and main-loop routines match one for one with no differing data references; the bracket routine's
  frame numbers and the 5-pixel corner offset were also read directly in v1.0. The camera mode's
  built-in value is the same in both.
- PCK clip measurements: `UFODATA/VEHICLE.PCK` (128 frames) and `SAUCER.PCK` (895 frames) from the
  CD image.

## 1. Selection brackets

### When they are drawn

The isometric city view first draws the map, then goes through a depth-sorted list of moving
objects. For each vehicle it draws the sprite, then redraws the city tiles that stand in front of the
vehicle over it (so buildings hide it), and only then draws the four corner brackets if the vehicle
is:

| Vehicle | `vs_icon` frames |
|---|---|
| The primary selected vehicle (the one shown in the vehicle panel) | 72-75 |
| The vehicle the primary selected vehicle targets, when a flag on the selected vehicle is 1 (likely "attacking a vehicle"; not checked) | 76-79 |
| Any other selected vehicle | 80-83 |

OpenApoc already uses the same frames for the same three cases.

Because the brackets come after the redraw of the tiles in front, buildings never cover them: they
are drawn on top of the scenery. Only a moving object later in the same list (one further in front)
could paint over them.

### The rectangle

The rectangle is the vehicle's current sprite frame, read from the frame's PCK header: its left,
right, top and bottom clip values. In screen pixels, relative to where the sprite is drawn:

- left edge = left clip - 1, right edge = right clip + 1
- top edge = top clip - 1, bottom edge = bottom clip + 1

If the frame header cannot be used, the sprite's full width and height are used instead.

The rectangle is then clamped to the 640 x 352 view: left and top are kept within the view, right
and bottom are kept at most 640 and 352, and right and bottom are always at least one more than left
and top.

### The corners

Each corner image is 5 x 5 pixels. They are drawn with their top-left pixel at:

| Corner | Position |
|---|---|
| Top-left | (left, top) |
| Top-right | (right - 5, top) |
| Bottom-left | (left, bottom - 5) |
| Bottom-right | (right - 5, bottom - 5) |

So the brackets hug the vehicle sprite: they sit one or two pixels outside the drawn vehicle, and
change size as the vehicle turns or banks.

### PCK clip values compared with the pixels

Measured over every frame of `VEHICLE.PCK` and `SAUCER.PCK`:

- left clip = the leftmost non-transparent column
- right clip = the rightmost non-transparent column + 2
- bottom clip = the lowest non-transparent row + 1
- top clip = the topmost non-transparent row - 1 (in 5 of the 128 vehicle frames it is the topmost
  row itself)

OpenApoc loads a PCK frame as an image of right clip x bottom clip pixels, and its `Image::bounds`
holds the leftmost and topmost non-transparent pixel. So, in OpenApoc's terms, the rectangle is:
left = `bounds.p0.x` - 1, top = `bounds.p0.y` - 2, right = `size.x` + 1, bottom = `size.y` + 1.

## 2. Camera mode

The city view has a camera mode, a global saved in the city save game. Its built-in value is
**1**. In practice it has two values:

| Mode | Camera |
|---|---|
| 0 | Does not follow anything |
| 1 | Centres on the selected vehicle every frame |

The camera button at the top left of the city panel switches between them: any non-zero mode
becomes 0 and 0 becomes 1. It shows `icon_m` frame 19 in mode 1 and nothing in mode 0.

The program also contains a mode 2 (edge scrolling, below), an `icon_m` frame 20 for it in the
button's drawing code, and a handler that cycles 0 -> 1 -> 2 -> 0. That handler sits in a second
switch of the city input routine whose selector is always 0, so it can never run, and nothing else
sets mode 2. Players only ever see two modes. (An earlier version of these notes said the button
cycles through three modes; the user, from playing the game, pointed out there are only two, and
the dead switch explains it.)

### When the camera follows

Every frame of the city loop, the camera follows a vehicle when all of these hold:

- The owned-vehicles tab is active and has a primary selected vehicle, or the hostile-vehicles tab is
  active and has one. That vehicle is followed.
- The game is not paused.
- The vehicle is out in the city, not inside a building.
- A vehicle field that is non-zero while it is moving (likely its speed or current order) is
  non-zero, and two other vehicle flags are clear (not identified).
- A UI state value is not in 2..6 (not identified; probably a modal mode such as giving an order).

Then:

- **Mode 1**: the camera centres on the vehicle (the vehicle's screen position goes to the middle of
  the 640 x 352 view).
- **Mode 2 (unreachable)**: each vehicle has a horizontal and a vertical margin (two vehicle
  fields; what sets them was not checked). While the vehicle is more than the margin inside the
  view, the camera stays still. When the vehicle comes within the margin of an edge, the camera jumps so that the vehicle
  sits at the margin on the opposite side, so the view shows the area it is heading into. The
  direction comes from the vehicle's facing (eight directions); the camera also jumps on the other
  axis when the vehicle is heading towards that axis's edge and is within 64 pixels (horizontal) or
  35 pixels (vertical) of the margin on that side.

Selecting a vehicle in the vehicle list makes it the primary selected vehicle, so with the default
mode the camera follows it as soon as it is moving.

## 2a. Where a vehicle is drawn

Checked 2026-12-28 in the GOG build (`0x30D60` sets each vehicle's screen position, `0x311F0`
draws it), after upstream PR #1816. A tile's picture and a vehicle's use the same screen origin.
Relative to the top of the picture of the tile it is in, the top of a vehicle's sprite is
`16 - image position 2 - height`:

| Vehicle | Image position 2 | Height above the tile's floor | Sprite top against the tile's picture |
|---|---|---|---|
| Flying (1 x 1) | 32 | 0 | 16 pixels above |
| Road | 16 | 2 on a flat road, 2 to 17 along a slope (track table `0xD6A00`) | 2 pixels above |
| Overspawn | 104 | the ground's height (`0x41CE0`) | 88 pixels above on ground of height 0 |

**OpenApoc** took 3/4 of image position 2 for every type (`extract_vehicles.cpp`). For 1 x 1
flying craft this is exact, because they are positioned half a level above the floor. Road
vehicles and the Overspawn are positioned on the ground (height 0 on a flat road), so they were
drawn too low: road vehicles by 6 pixels (offset 12), the Overspawn by 26 (offset 78).

**Fixed 2026-12-28.** Road vehicles have offset 18: the full 16 (PR #1816 stops there, 2 pixels too
low) and 2 for the road's own height, which is right on slopes too (within a pixel). The Overspawn
has 104. The offset is stored with the vehicle types: the extractor writes the new ones and
`GameState::initState` corrects them in older saves. Worked out from the numbers, not compared with
the original on screen.

## 3. OpenApoc

**Fixed 2026-12-03:**

- Bracket size. OpenApoc sized the brackets from the vehicle type's voxel size (one size per
  facing), which for most vehicles is far bigger than the sprite. `CityTileView::render` now builds
  the rectangle from the drawn sprite as in section 1 (`TileObjectVehicle::getIsometricImage` gives
  the sprite), with the original's corner offsets and clamping.
- Camera follow. OpenApoc's follow (`CityView::followVehicle`, the "camera mode" checkbox) started
  off; it now starts on, like the original's mode 1.
- Followed vehicle shaking. The original keeps screen positions in whole pixels, so a centred
  vehicle stays on the same pixel. OpenApoc drew city objects at fractional screen positions, so
  the followed vehicle hopped a pixel back and forth against the map and its brackets, in the
  directions where it moves a fraction of a pixel per frame. City objects, the vehicle sprite and
  the view offset (`TileView::getScreenOffset`, now floored) are now in whole pixels.

**Still different:**

- The mode is not saved. Every new city view (for example after a battle) starts with follow on.
- The top edge is one pixel higher than the original for the few frames whose top clip equals the
  topmost pixel row (5 of 128 vehicle frames), because OpenApoc does not keep the top clip value.
- The rectangle is clamped to OpenApoc's view size, not 640 x 352.
- Target brackets: the original draws them only for the primary selected vehicle's target (when its
  flag is 1). OpenApoc draws them for the attack or recovery target of every selected vehicle, and
  uses its own bracket images for follow targets.
- OpenApoc also follows the vehicle of a selected agent on the agents tab; the original only
  follows from the two vehicle tabs.
- OpenApoc's follow needs the vehicle to have a mission; the original's matching condition was not
  identified exactly.

## Open questions

- What the vehicle flag that enables the target brackets means (likely "attacking a vehicle").
- The other conditions on following: the two vehicle flags and the UI state values 2..6.
