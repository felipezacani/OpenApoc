# City rules: behaviour of the original game

Reverse-engineered behaviour notes for the city outside the vehicle AI (which is in
[vehicle-ai-spec.md](vehicle-ai-spec.md)), written from reading the original's final (GOG) city
program, `UFO2P`. They contain no original code, decompiler output or disassembly; addresses are
given as evidence only. Written 2026-12-24 for milestone 2 of [vanilla-plan.md](vanilla-plan.md);
the gaps they close are in [vanilla-audit/city.md](vanilla-audit/city.md).

Units: the original's clock runs at 36 ticks a second, OpenApoc's at 144, so one original tick is
4 OpenApoc ticks. The original's `random(n)` returns 0 to n inclusive.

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
