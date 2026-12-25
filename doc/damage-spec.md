# Damage to battle units: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-03. Addresses are GOG addresses unless marked v1.0.
- Checked against CD v1.0 (`TACP.EXE` SHA-1 `af32ccc371c153c514fb8e3cc80e765de380aef9`): the
  damage routine's v1.0 twin (`0x5F860`, called from `0x5F72C`) has the same steps, tables and
  constants.
- Prompted by play on 2026-12-03: a brainsucked soldier in Megapol armour could not be hurt by the
  squad's Megapol laser sniper guns and M4000, so the first mission could not be finished.

## Where it happens

- A projectile hitting a unit (`0x5F130`, v1.0 `0x5F72C`) rolls the damage as
  `power / 2 + random(power)`, i.e. 50% to 150% of the ammo's damage, the same as OpenApoc's
  `randDamage050150`. Damage types of one class (class 5 in the payload record) go to a separate
  routine (`0x5FEA0`, not analysed); a few special types (0x1E..0x22) are handled apart. Everything
  else goes to the damage routine below with the body part hit, then to the AI's damage tallies
  (`0x95880`, battle-ai-spec.md).
- The damage routine (`0x5F240`, v1.0 `0x5F860`) is also called from explosions and other effects
  (`0x7AFB0`, `0x7B090`, `0x7C9C0`, `0x84400`, `0x84C30`; not analysed one by one).

## The damage routine (confidence: high)

In order, for a hit of D points of damage type T on body part P:

1. A unit with no health left is not affected.
2. **Shield.** When the unit has shield points S and type T is one that shields stop (a per-type
   flag): D = D x shield modifier for T / 100. If D < S, the shield loses D points and the hit
   stops here. Otherwise the shield drops to 0 and the **whole** D carries on: the shield's
   remaining points are not taken off the hit (the code zeroes the shield before subtracting it;
   checked in the disassembly). See "Shield" below for where S comes from.
3. **Worn armour** (units whose kind has body-part armour slots: the kind byte at unit +0x45 is 0).
   The armour item on part P has a current armour value A (kept in the item record at +0x0E; it
   only goes down. Its starting value was not traced; OpenApoc's extractor starts it at the armour
   type's rating):
   - no armour item on P: D = D x the unit's own damage modifier for T / 100;
   - otherwise D' = D x the armour's damage modifier for T / 100, then
     - the armour loses `D' x 3 / A` points (integer division), on **every** hit, whether or not
       the hit gets through; when that loss is A or more the armour item is destroyed;
     - if D' <= A (A as it was before this hit) the hit does no damage;
     - otherwise D = (D' - A) x the unit's own damage modifier for T / 100.
4. **Natural armour** (other kinds): the unit holds a natural armour value N per body part.
   - N = 0: D = D x own modifier / 100;
   - otherwise D' = D x own modifier / 100; N loses `D' x 3 / N` points (to 0 when the loss is N or
     more); D = D' - N when D' > N, else 0.
5. For unit kinds below 2 (byte +0x45) hit on parts 0, 2 or 3 (legs, left arm, right arm), D is
   capped at max health / 3 (aim-and-cap-spec.md B). This comes after step 6's roll, which uses
   the uncapped D.
6. A hit over max health / 8 rolls random(100) < D x 100 / max health for a wound on the part,
   unless the part already has one (+0x52 + part); the wound is added after the hit, only if the
   unit is still up (aim-and-cap-spec.md D).
7. D at or above the remaining health brings the unit down (`0x60080`, not analysed); otherwise D
   is taken off health and added to a damage total on the unit (+0x40). The player's units report
   being wounded when their health falls below 2/3 or 1/3 of max health (confidence: medium).

### Worked example: the first mission

Megapol laser pod: damage 26, so a roll of 13..39. Megapol armour: body 45, helmet 44, legs 42,
arms 38, damage modifier 100% for laser. The first hits on the body, helmet and legs do nothing
to the soldier, but each takes 0..2 points off that piece of armour (`D' x 3 / A`, with integer
division about 1.3 on average at 45). On the arms a top roll of 39 already gets 1 point through
and takes 3 points off the armour. The loss per hit grows as the armour wears, so after a few
hits per part rolls start getting through, and repeated fire kills an armoured soldier. M4000 AP
rounds (damage 21, roll 10..31) work the same way, more slowly.

## Shield (confidence: high)

Settled 2026-12-24 in the GOG TACP (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`).

- **Items.** Every Personal Disruptor Shield item has a charge. At the start of a battle every
  shield item is set to 100 (`0x12E50`, `0x57620`).
- **The unit's shield.** The unit has shield points S and a maximum M. The re-sum `0x576B0` sets
  M = 100 per shield item the unit owns and may use (anywhere in its inventory; an alien item
  must be researched for X-COM, `0x23BB0`) and S = the sum of their charges, at most M. It runs at
  the start of a battle, whenever the inventory changes, and when an item is destroyed (`0x59540`).
  Because a charge never goes above 100, S is always the sum of the charges.
- **Recharge.** Once a second (`0x65A10`), if S < M, S gains 1 and so does the first shield item
  whose charge is 99 or less (`0x646F0`). That is the only recharge: the general item recharge
  (`0x5A7E0`, every 144 ticks) reads the shield's general record (number 24, item kind 8), whose
  rounds and recharge are both 0, so it never changes a shield. (The rounds 120 / recharge 40 in
  the next record, number 25, are the teleporter's.)
- **Hit** (step 2 above): D < S takes D off the items in order (`0x64660`): each item that has D
  or less left is destroyed and the rest goes to the next. D >= S destroys every shield item of the
  unit (`0x645C0`) and S, M become 0.
- **Stun** does not touch S (see "Stun").

So a full shield on a unit regains 1 point a second and a broken shield is gone.

## Stun (`0x5FEA0`, confidence: high)

Damage of the stun class (OpenApoc's `EffectType::Stun`) goes to its own routine, for D points of
type T:

1. If the unit has shield points S and T is one that shields stop: D = D x shield modifier / 100;
   D < S gives 0, otherwise D - S. The shield is not drained.
2. Humanoid with an armour item on the part hit: D = D x armour modifier / 100, minus the armour
   **type's** rating (not the worn item's current value); other kinds: D = D x own modifier / 100,
   minus the natural armour.
3. D = D x the unit's own modifier / 100.
4. Stun goes up by D, at most to 255, and the unit falls when its stun reaches its health
   (`0x5FC20`).

The shield modifier for the stun type is 0 in the data, so in play a shield stops every stun hit.

## Comparison with OpenApoc (`BattleUnit::applyDamage`)

- **Fixed 2026-12-03 (armour wear).** OpenApoc took the armour value off the modified damage and
  returned when nothing got through, so armour only wore down on hits that penetrated, by
  `damage / 10 + 1`. A soldier in full Megapol armour was immune to the Megapol laser sniper gun
  and the M4000 forever, apart from the laser's top roll on the arms (1 point, which also wore the
  arm armour). Now worn armour loses `D' x 3 / A` on every hit (types that `dealsArmorDamage()`),
  is destroyed when that loss reaches A, and the hit is checked against A as
  it was before the hit.
- **Own modifier after armour** (fixed 2026-12-25): OpenApoc did not apply the unit's own damage
  modifier to what gets through worn armour. The human and mutant modifiers are 100 except toxins
  A, B and C (25), anti-alien gas and the dimension destabiliser (0), so a toxin through armour hurt
  a soldier four times too much. `BattleUnit::applyDamage` now scales what gets through worn armour
  by the unit's own modifier (not for stun, which has its own path, nor for smoke, which ignores
  the armour value). Test: tests/test_og_limb_cap.cpp.
- **Natural armour wears** (fixed 2026-12-25): it wore only through the Entropy enzyme
  (`BattleUnit::naturalArmorLoss`). Now every hit of a type that wears armour (`dealsArmorDamage`)
  adds `D' x 3 / N` to `naturalArmorLoss` for the part (at most N), N being the natural armour
  left, for every body kind but 0. Body kind 0 keeps the fork's turrets (an OpenApoc addition with
  natural armour 35) unchanged; humans have none. Test: tests/test_og_limb_cap.cpp.
- **Shield** (fixed 2026-12-24): OpenApoc took a hit off the first shield item only and stopped the
  hit even when that shield broke; each item recharged by itself, 1 point per 4 s (12 a turn), one
  item at a time. Now the shield points are the sum of the items, a hit drains them in order, the
  first item that is not full regains 1 point a second (`BattleUnit::rechargeShields`), and items
  are full at the start of a battle (`BattleUnit::init`). **Collapse: not followed on purpose.** In
  the original a hit at or above the shield points breaks every shield and the **whole** hit goes
  on, which looks like a bug (the code zeroes the shield before taking it off the hit); the fork
  lets only the excess through.
- **Stun** (fixed 2026-12-24): OpenApoc drained the shield with stun like any hit, used the worn
  item's current armour value, skipped the own modifier and capped stun at power + max health.
- **Max health / 3 cap** (step 5, fixed 2026-12-25): see aim-and-cap-spec.md B.6.
- **Wounds** (step 6, fixed 2026-12-25): every hit over max health / 8 could wound, a part
  already wounded or a killing hit included, with a roll of 0..99; see aim-and-cap-spec.md D.2.
- **Which damage types wear armour**: OpenApoc says all but stun, smoke, fire and psionic. The
  original's damage type numbers have not been mapped to OpenApoc's, so whether it matches is open.

## Open questions

1. The separate routine for damage class 5 (`0x5FEA0`) and the special types 0x1E..0x22.
2. Settled in aim-and-cap-spec.md B.2 and B.3 (body parts and body kinds).
3. Settled in aim-and-cap-spec.md D (a wound on the part).
4. The per-type shield flag (`0x1B25FC`) and which types it lets through.
