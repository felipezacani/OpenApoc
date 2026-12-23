# Combat experience: behaviour of the original game (CD v1.0)

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain no
original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Build: X-COM: Apocalypse CD "XCOM APOC V1.00 25 June 1997".
  - `TACP.EXE` SHA-1 `af32ccc371c153c514fb8e3cc80e765de380aef9`
  - `UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`
- Also checked against the patched GOG build (`TACP.EXE` SHA-1
  `48ef00969d8880a0a152de1b652853fa7ac27393`, from the GOG install, 2026-12-02): the experience
  routine (GOG `0xB2510`) and the result writer (GOG `0x156A0`) use the same data, record offsets
  and constants; the builds differ only in how the compiler encoded them. Everything below holds
  for the patched build too, including the speed bug.
- Method: static analysis in Ghidra 12.0.4 of an ELF made by `tools/le2elf.py`. Function names
  below are this project's Ghidra addresses (CD build), for re-finding the code, not for copying.

## Where it happens

- At mission end the battle program applies experience to each unit's stats (TACP `0xB3F74`), then
  writes per-unit results to `scenario/unitr.dat` (TACP `0x15494`). Both are called in that order
  from the end-of-mission sequence (`0x10A37`, `0x10A92`).
- The city program reads `unitr.dat` (UFO2P `0xB1DC0`) and copies the finished stat values into
  the agent records (UFO2P `0xB21A8`). The city side applies **no** experience formula. It also
  increments one agent counter by 1 and adds 10 to another field (likely missions and a score-like
  value; not investigated).

## Who trains (confidence: high)

A unit is processed only if all of these hold:
- it is alive (current health > 0);
- it belongs to the player's side;
- its type flag is not 2 (very likely androids; matches OpenApoc's `canTrain`).

## Stat scales used below

Original value -> OpenApoc value: accuracy `100 - x`, bravery `x * 10`, stamina `x * 10` internal
(display = internal / 20), others 1:1. Formulas below are stated in **OpenApoc/displayed terms**
unless marked "original units".

## Rules

### Accuracy (formula confidence: high; accrual: medium)
- Hit counter is capped at 40 **at conversion time**.
- Gain = `ceil((96 - accuracy) * floor(hits / 4) / 100)`, never above 96.
  (The original stores accuracy inverted and truncates the stored value, which is what produces
  the ceiling on the displayed value.)
- **Accrual differs from "+1 per hit"**: the only place the counter grows adds
  `max(1, floor(floor(P / 24) / 8))` per event, divided by a further 4 (still minimum 1) for some
  weapon/projectile class flagged in a per-type table. `P` is the integer part of a 16.16 field of
  the projectile (offset `0x156`). Likely distance travelled (24 = voxels per tile?), which would
  make long-range hits worth more. **Not yet confirmed** what `P` is, nor which class is divided by 4,
  nor that the event is a hit rather than any shot.

### Reactions (formula confidence: high; accrual: low)
- Gain = `min(floor(reaction_count / reactions), 5)`, stat capped at 100.
- No guard for reactions = 0 in the original (would divide by zero).
- The counter is incremented in weapon-firing code next to per-hand timer setup. Whether it
  counts reaction **shots** or reaction **hits**, and whether it is turn-based only, is unresolved.

### Stamina (confidence: high)
- XP = stamina points actually drained during the battle, in original units (0..200 scale): drained
  while moving with exertion, an extra point per tick in one movement mode (probably running), and up
  to 3 at a time under another condition. When stamina is empty nothing is drained and no XP accrues.
- Gain (original units) `g = floor(XP / max_stamina)`; max stamina += `g`, capped at 200 (display 100).
- No per-mission cap on the stamina gain itself.

### Speed (confidence: high for v1.0 CD build)
- The original computes `min(floor(g / 2), 5)` from the same `g` as stamina, capped at 100, **but
  adds it to a battle-only working field** (the per-turn value derived from speed, reset to
  speed / 4 each turn), not to the persistent speed stat. The result file only saves the persistent
  field, and nothing copies the working field back. **In CD v1.0, combat never raises speed.**
- Intended rule (what the code was evidently meant to do): speed += `min(floor(g / 2), 5)`.
- Check the patched Steam/GOG build before deciding which behaviour "vanilla" means.

### Health (confidence: high)
- Kill score = sum of the score values of enemies this unit killed.
- Gain = `min(floor(kill_score / 15), 2)`, added to **both** current and maximum health, each
  capped at 100.

### Bravery (confidence: high)
- Only if bravery is not 0 and bravery < 100.
- Gain of +10 if `floor(kill_score / (bravery / 10)) > 5`, i.e. `kill_score >= 0.6 * bravery`.
- UFOpaedia states "kill score / bravery > 0.5"; the binary's threshold is effectively 0.6 because
  of integer division on the stored (bravery / 10) value.

### Not trained from combat
- Strength and psi stats are not touched by the experience routine.

## Comparison with OpenApoc (master @ d06cc102, `BattleUnit::processExperience`)

| Rule | Original CD v1.0 | OpenApoc | Match |
|---|---|---|---|
| Eligibility | alive, player side, not android | `canTrain` only (called for living agents) | likely |
| Accuracy gain formula | as above | same | yes |
| Accuracy XP per event | `max(1, P/24/8)` (/4 for a class) | +1 per hit | **no** (needs `P` identified) |
| Hit cap 40 | at conversion | at accrual (+1 steps, equivalent for +1) | yes for +1 |
| Reactions gain | `min(rh / reactions, 5)` | same, guarded for 0 | yes |
| Reactions accrual | firing code, shot vs hit unresolved | TB only, on hit while interrupting | unverified |
| Stamina gain | `floor(XP / max_stamina)` orig. units | `(spent/20) / displayStamina`, `*10` internal | yes (same scale) |
| Speed gain | lost in v1.0 (intended `min(g/2, 5)`) | `min(g, 5)` | **no** |
| Health | `min(K/15, 2)` to current and max | +1 at 15-29, +2 at 30+, to current and modified | yes |
| Bravery threshold | `K >= 0.6 * B`, none if B = 0 | `2K > B`, gains if B <= 0 | **no** |

## Open questions

1. What is projectile field `0x156` (distance?), which projectile class gets the extra /4, and is
   the accrual on hit only?
2. Reaction counter: shot or hit, and turn-based only?
3. Answered 2026-12-02: the patched GOG build does not fix the speed field; its experience
   routine has the same logic. Whether "vanilla" should copy the bug is a design decision.
4. Stamina drain conditions (fields `0x104`, `0x21C`, `0x100`/`0xF8`, `0x2BD`): map to OpenApoc
   movement states.
