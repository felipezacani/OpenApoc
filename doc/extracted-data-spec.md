# Extracted data tables: behaviour of the original game

Reverse-engineered notes on the original's data tables and the rules that read them, where
OpenApoc's extracted data or its patches (`data/common_patch`, `data/difficultyN_patch`) had to be
corrected. Written from analysis of the original executables; no original code, decompiler output
or disassembly is copied here.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` and `TACP.EXE`, the reference build),
  2026-12-24. Addresses are GOG virtual addresses of the ELF conversions.
- Started from the audit in [vanilla-audit/data.md](vanilla-audit/data.md); every rule below was
  read again in the original.

## 1. X-COM recruits' stats (confidence: high)

- Every person (X-COM recruits and the applicant pool included) is created by one routine
  (UFO2P `0x79350`). Each stat is the agent type's base value plus `random(increment)`, which
  is 0 to increment inclusive. The type table is at `0xF3ED0`, 47 records of 106 bytes; stamina is
  at +0x0A (base) and +0x0B (increment), strength at +0x0E and +0x0F.
- X-COM recruits use type 0 (human), 14 (android) and 15 (hybrid, the Alien Grey record):

| Type | Stamina (stored) | Stamina (shown) | Strength |
|---|---|---|---|
| Human (0) | 80 + 0..40 = 80-120 | 40-60 | 40 + 0..15 = 40-55 |
| Android (14) | 120 + 0..50 = 120-170 | 60-85 | 55 + 0..30 = 55-85 |
| Hybrid (15) | 100 + 0..40 = 100-140 | 50-70 | 30 + 0..10 = 30-40 |

- The original stores stamina at twice the value its screens show: the agent screen's stat bar
  and number show the stored value halved (UFO2P around `0x7DF7C`, before the bar is drawn by
  `0x874C0`). Daily training rolls against the stored value (0-199, so up to 200 stored, 100
  shown).

**OpenApoc.** Stamina is kept as the original's stored value x 10, and every screen shows it
through `AgentStats::getDisplayStaminaValue` (stored / 20), which is the original's halving. The
three X-COM agent types in `data/common_patch/gamestate/agent_types.xml` held the shown values
(40-60, 50-70, 60-85) instead of the stored ones, so recruits had half the original's stamina,
and human strength went up to 60. Fixed in the patch: stamina 80-120, 100-140, 120-170; human
strength 40-55. The other stats of the three types already matched the table.

## 2. One projectile per vehicle weapon shot (confidence: high)

- The vehicle fire routine (UFO2P `0x59E20`) creates one projectile per shot (one call to the
  projectile routine `0x543D0`), takes one round and sets the reload to fire delay / 2 plus a
  random part. The other three callers of `0x543D0` (`0x5A5A0`, `0x5AE20`, `0x5B2C0`) also make one
  projectile each, with no loop around the call.
- The vehicle weapon record (`0x129B3C`, 34 bytes) has no burst count, and the projectile routine
  has no case for any single weapon.

**OpenApoc.** `data/common_patch/gamestate/vehicle_equipment.xml` gave the Airguard Anti-Air
Cannon `burst 2`, two projectiles per shot, doubling its damage rate. Removed: every vehicle
weapon fires one projectile per shot.

## 3. Projectile trail sprite rows (confidence: high)

- Both programs keep rows of 36 bytes that say which small sprite is drawn at each point of a
  projectile's trail (battle `0x1B29BA`, 14 rows; city `0x12A100`, 15 rows). Byte 0 of a row is
  the trail length; the sprite numbers follow from byte 1, and 255 is a gap (nothing drawn).
- Battle: a new projectile takes its trail length from byte 0 of its row (`0x5C640`). The trail
  grows by one point per step up to that length (`0x5D693`), and the point *i* from the head is
  drawn with the sprite in byte 1 + *i* (`0x5EDE0`). Sprites stored after the length are never
  drawn (row 9 has two).
- City: the trail length comes from the weapon record (+0x0A) instead, and point *i* is drawn
  with byte 1 + *i* of the row (`0x571A0`).

**OpenApoc.** Both extractors read the sprites from byte 0, so the head was drawn with the sprite
whose number is the length, every sprite moved one point back, the battle trail was made one point
too long (it ran to the last sprite in the row) and the city trail lost its last sprite. Fixed:
the row's first byte is read as the length and the sprites from byte 1. The Disruptor Multi-Bomb
fragment, which `data/common_patch/gamestate/vehicle_equipment.xml` defines by hand, still holds a
copy of the old reading (its first sprite is 35, the length of its row); it is left to the
Multi-Bomb change (vanilla-plan.md milestone 2 item 9).
