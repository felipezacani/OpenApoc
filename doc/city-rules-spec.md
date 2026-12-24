# City rules: behaviour of the original game

Reverse-engineered behaviour notes for the city outside the vehicle AI (which is in
[vehicle-ai-spec.md](vehicle-ai-spec.md)), written from reading the original's final (GOG) city
program, `UFO2P`. They contain no original code, decompiler output or disassembly; addresses are
given as evidence only. Written 2026-12-24 for milestone 2 of [vanilla-plan.md](vanilla-plan.md);
the gaps they close are in [vanilla-audit/city.md](vanilla-audit/city.md).

Units: the original's clock runs at 36 ticks a second, OpenApoc's at 144, so one original tick is
4 OpenApoc ticks. The original's `random(n)` returns 0 to n inclusive.

## 1. Fuel

**Burning.** Every 5 game minutes (`0x62780`, from the 5-minute step `0x4A9D0`) each X-COM craft
that is out in the city (not docked) and in the current city burns **its weight / 50** fuel
points from its first engine (`0x62D00` finds it; the divisor `[0xE7320]` is 50). The weight is
the type's plus every fitted item's (`0x772A0`). Moving, hovering or parked on the ground makes
no difference. Only X-COM craft burn fuel; nothing is spent on entering a building.

**The tank** of an engine holds its item capacity x 1000 points (filled at creation,
`0x5D9CC`). A Hawk with its standard fit weighs about 5,450 and burns 109 a step from 16,000:
about 12 hours aloft. A Phoenix Hovercar flies about 52 hours.

**Low and out of fuel.** After the burn:
- at 0 or less, the craft explodes and is lost, "Vehicle out of fuel" (24.30, message type 5);
- with one step (weight / 50) or less left, and a home base, the craft is ordered home; the
  "Vehicle low on fuel" message (24.29, type 8) is posted unless its order already was its home.

A docked X-COM craft with one step or less of fuel is not allowed to launch (`0x62DB0`), with the
same low fuel message.

**Refuelling** (`0x629E0`, the 5-minute step for a docked craft): at a building with an X-COM
base, an engine that is not full takes **one unit** of its ammunition item (Fusion Powerfuel or
Elerium) from the stores and gains up to 1000 points (`[0xE7324]`), never more than it is
missing. "Vehicle refuelled" (45.13, type 13) is posted when the tank becomes full. "Not enough
fuel to refuel vehicle" (45.14, type 14) is posted when the stores are empty, once per stay
(a flag in the craft), and when they run out before the tank is full. The original says nothing
in two corner cases (exactly one unit left that fills the tank, or a step with one unit left
that does not finish it); OpenApoc posts the obvious message there.

**Display.** The vehicle stats screen shows the fuel as a percentage of the tank (`0x62D40`).

**OpenApoc.** Engines hold their fuel in points (`VEquipment::getMaxAmmo`), stores count units;
part units go back to the stores rounded down when an engine is taken out, and fitting an
engine at a base fills it from whole units. Saves from before this rule held units; they are
multiplied by 1000 on load (`GameState::fuelInPoints`). The "crash when out of fuel" option
(`OpenApoc.NewFeature.CrashingOutOfFuel`) still decides between a crash and the original's
explosion.

## 2. Weapons with no ammunition item

Every vehicle equipment record (table `0x1296A4`, 24 bytes each) names its ammunition item at
+8, or -1 for none. The weapons with none are the two lasers that carry no capacity, the Light,
Medium and Heavy Disruptor Beams (capacity 450, 350, 100), the Plasma Defense Array (250) and one
ground weapon with no capacity. A weapon may fire when it has rounds left **or** has no
ammunition item (`0x59B70`); a shot takes a round only when there are rounds (`0x5A35F`). At
creation only items with an ammunition item get rounds (`0x5D9B2`-`0x5D9F0`), and the rearm step
(`0x5E690`) skips the rest. So those weapons never run dry, on UFOs and X-COM craft alike, and
their capacity is never used.

OpenApoc treats a weapon with `max_ammo` 0 as one that never runs dry, so the extractor gives
these weapons `max_ammo` 0. Saves made before the change keep the old rules data.

## 4. Investigate and Raid refused for a destroyed building

A building counts as **destroyed** when it is in the human city and below 10% intact: 10 x the
value of its general tiles still standing (levels 0-9 of its footprint) is below the total it
had at new game (`0x70B70`; the same measure as doc/first-infestation-spec.md 4). The building
screen's Investigate button (`0x714B6`) and Raid button (`0x717E1`) test it before anything else
and refuse with "Cannot investigate as building destroyed" (37.371) and "Cannot raid as building
destroyed" (37.372), each in a box with an OK button. Buildings in the alien dimension are never
refused this way.

OpenApoc: `Building::isDestroyed`; the building screen uses it for both buttons.
