# The Entropy enzyme: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-24. Addresses are GOG addresses.
- Lead from [vanilla-audit/battle-effects.md](vanilla-audit/battle-effects.md) section 2.19,
  re-read in the program (one claim corrected, see section 3).
- One original tick is 1/36 s, 4 OpenApoc ticks.

## 1. The hit (projectile routine `0x5CDD0`, after the hit call that returns to `0x5D9B9`)

An Entropy projectile (the Entropy Pod, OpenApoc's `DAMAGETYPE_ENTROPY_ENZYME_SPECIAL`) first hits
like any other projectile (`0x5F130`: rolled damage, shield, armour, health). Then:

1. D is the Entropy Pod's damage, 18, not rolled.
2. If the unit has shield points S: D < S takes D off the shield (in order, as a health hit does,
   [damage-spec.md](damage-spec.md) "Shield") and nothing more happens; otherwise every shield
   breaks and the **whole** D goes on. No shield modifier is applied here.
3. If D is still above 0, the unit's Entropy counter E goes up by D, at most to 255, and the
   attacker is remembered.

So each hit that is not stopped adds 18, whatever the target.

## 2. The counter at work (`0x222A0`)

Every 6 original ticks (24 OpenApoc ticks) in real time, for a unit with E above 0:

1. Entropy gas is placed on the unit's tile (`0x225E0`; strength 2 E + `random(10)`, at most 63).
2. **Armour.**
   - A unit that wears armour (the humanoid kind): one worn piece chosen at random loses E points.
     If that takes it to 0 or less it is destroyed and the points it lacked go on; otherwise
     nothing goes on.
   - A unit with natural armour: every part loses E / (parts left, this one included), at least 1,
     going through the parts in order (so the last part loses E). What a part lacks goes on.
   - A unit with neither: all of E goes on.
3. **Carried items.** If points go on, they are shared by size: with T the sum of width x height of
   every item the unit carries (armour included, the built-in weapons of aliens left out), each item
   loses width x height x max(1, points / T) and is destroyed at 0 or less. A destroyed piece of
   armour or item is removed with the "set off" flag (`0x59540`), so grenades, guns, clips and the
   items with a blast of their own go off as described in
   [explosions-and-hazards-spec.md](explosions-and-hazards-spec.md) 5.1
   (`AEquipment::destroyedByDamage`).
4. Nothing reaches the unit's health. E falls by 1.

Turn-based play: between rounds the original simulates 400 of its ticks, about 66 steps.

## 3. Comparison with OpenApoc

Fixed in the fork (commit "Entropy follows the original"):

- OpenApoc added 2 x the rolled power to the counter, only when the hit got past the shield, and
  stepped every 16 ticks; it ate one random item by E / 2 and left aliens and civilians alone.
  Now the hit adds the Pod's damage after its own shield check, steps come every 24 ticks (1600
  ticks per turn-based round), and armour, natural armour (new saved value
  `BattleUnit::naturalArmorLoss`, also used by the damage routine) and items are eaten as in
  section 2.
- **Not followed on purpose:** a hit that breaks the shield passes only the excess, as for health
  hits ([damage-spec.md](damage-spec.md) "Shield").
- **Audit correction:** the first audit said that what is left after the items "hits the unit 5
  or 6 times". That code is never reached: the routine clears what is left whenever it reaches the
  items step, whether or not the unit carries anything. It also said items are eaten "by weight x
  size"; it is by width x height only.
- **Gas** (section 2, step 1): OpenApoc placed the gas on every Entropy step and also whenever
  the unit moved to another tile; now on the Entropy steps only. The strength rule and the smoke
  model are the hazards lane's (`spawnEnzymeSmoke`,
  [explosions-and-hazards-spec.md](explosions-and-hazards-spec.md)).
