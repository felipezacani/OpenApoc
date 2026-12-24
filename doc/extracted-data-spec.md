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
