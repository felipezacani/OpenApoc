# Upstream pull requests checked against the fork

Other people's pull requests at `OpenApoc/OpenApoc`, #1725 to #1816, compared with fork `master`
on 2026-12-28. The bugs the fork still had were fixed and the useful extras taken over the same day.
Tests: `test_og_upstream_fixes` (each check fails on the old code or was reproduced on it) and
`test_scrollbar`.

## Fixed on the fork

| PR | Bug | Fix here |
|---|---|---|
| #1755 | A shot in flight whose firer had died crashed the game when it ended, once the game was saved and loaded in between | Loading drops such shots and looks up the firers of the others at once. Upstream also deletes the shots the moment their firer dies; here they fly on. `Vehicle::die` clears the vehicle as a target in every city |
| #1797 (closed unmerged) | An agent that went straight from one building to another (teleporting, the top speed's instant arrival) stayed on the old building's list; upstream reports a crash once that agent is dead | `Agent::enterBuilding` takes the agent off the list; loading drops stale entries of older saves |
| #1754 | No shot was ever fired at a target exactly above or below | Own fix: the arc is measured from the unit, not the muzzle ([battle-vision-spec.md](battle-vision-spec.md) 7). Upstream's patch does not help here, because the fork's muzzle is shifted by the weapon |
| #1731 (merged) | Any vehicle that gave up on a path was marked crashed | Only flying craft crash; a road vehicle with no route stops, as in the original ([city-rules-spec.md](city-rules-spec.md) 15) |
| #1816 | Road vehicles were drawn 6 pixels too low, and the Overspawn 26 (not in the PR) | Offsets 18 and 104 ([city-view-spec.md](city-view-spec.md) 2a); the PR's 16 leaves road vehicles 2 too low |
| #1769 | An enemy that changed stance, or a stale view in a save, was not looked at again | As the original: every unit looks once a second ([battle-vision-spec.md](battle-vision-spec.md) 7) |
| #1767 | The end delay was 9.6 seconds, shots in the air or not | As the original: 2.75 seconds once nothing is in flight, whatever the speed ([battle-end-spec.md](battle-end-spec.md) 7). The PR's delay follows the speed |
| #1789 (closed unmerged) | A scroll bar kept following the mouse after a message box opened during the drag | As upstream |
| #1788 (closed unmerged) | With `AllowNearbyVehicleLootPickup`, craft near a recovered UFO went home without having taken any loot | As upstream |
| #1739 (merged) | `AgentInfo::rank` was compared uninitialised for scientists and engineers | Initialised |
| #1726 (merged) | "Santuary Clinic" in the Ufopaedia | Spelling |

## Extras taken over

- #1775: with `AdvancedInventoryControls` (off by default) a double click does what Shift + click
  does. A plain click on a vehicle module no longer moves it (always on).
- #1777: a trackpad swipe scrolls the city and battle maps (`OpenApoc.NewFeature.TrackpadScroll`,
  on by default). One option instead of upstream's two. A notched wheel still zooms or changes the
  level, and Ctrl with a swipe zooms.
- #1779: with the improved city controls, a left click on an own base opens the building screen,
  as in the original, and a right click the base screen (they were the other way round).
- #1761 (merged): faster loading of game data.

## Looked at and not taken

- **#1753** (diagonal support in `BattleMapPart::findSupport`, `switch (d)` for `switch (d2)`): the
  original has no diagonal support. Only parts with support code 36 name two directions, and
  `0x85A90` accepts either wall on its own. The typo makes the diagonal code do nothing, which is the
  original's result, so "fixing" it would move away from the original.
- #1764 (logger state destroyed before the last log call at exit): the image destructors that
  logged went with the OpenGL renderers; no trigger found.
- #1768 (table of hostile units on screen): a debugging aid that shows what the player cannot know.
- #1747 (items of dead units stuck in the air): not reproduced, 38 dropped items all settled.
- #1730: stops UFO growth without the Organic Factory; not the original's rule
  ([first-infestation-spec.md](first-infestation-spec.md)).
- #1771 (non-Latin save names): the fork is English only.
- #1732 and #1759 (starting base planner), #1749 (off-road vehicle mod), #1748 (removes the ATV
  recovery option, off by default here), #1725, #1735, #1760, #1762 (documentation, formatting and
  test tools): nothing the fork needs.

## Already on the fork

Same or fuller rule: #1729, #1752 (defence and raids rewritten), #1756, #1757 (pods), #1758, #1773,
#1780, #1781, #1782, #1783, #1784, #1801, #1812, #1814.
