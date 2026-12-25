# Organisations: economy and diplomacy (GOG city program `UFO2P_GOG`)

A companion of [game-sequence-spec.md](game-sequence-spec.md), written from the reverse-engineered
GOG programs on 2026-12-23 (behaviour in our own words; no original code).

Behaviour description in our own words, 2026-12-23. Addresses are GOG code addresses; data
addresses are the same in v1.0 and GOG. File offsets are given for both executables: the v1.0
`UFO2P.EXE` (what OpenApoc's extractor reads, since `data/cd.iso` holds the v1.0 programs) and the
GOG `UFO2P_GOG.EXE`. 
## 0. Common data and conventions

- `random(n)` (`0x5CD00`) returns 0..n inclusive; n < 0 counts as 0.
- Difficulty d = 0..4 (`0xE0C9C`).
- Organisation indices: 0 X-COM, 1 Aliens, 2 Government, 3 Megapol, 4 Cult of Sirius, 5 Marsec,
  6 Superdynamics, 7 General Metro, 8 Cyberweb, 9 Transtellar, 10 Solmine, 11 Sensovision,
  12 Lifetree, 13 Nutrivend, 14 Evonet, 15 Sanctuary Clinic, 16 Nanotech, 17 Energen,
  18 Synthemesh, 19 Gravball League, 20 Psyke, 21 Diablo, 22 Osiron, 23 S.E.L.F.,
  24 Mutant Alliance, 25 Extropians, 26 Technocrats, 27 Civilian. Almost every loop runs 0..26;
  civilians take no part.
- Relations: three 28 x 28 signed-byte tables, entry [a][b] = a's attitude towards b.
  - `0x16EC28` current relation.
  - `0x16F388` "relation at last check": filled at new game; afterwards only the X-COM column
    ([org][0]) is updated, once an hour for one organisation in turn (section 3.1). Every other
    entry keeps its new-game value for the whole campaign.
  - `0x16F078` X-COM's last known view of a relation, 127 = unknown (filled with 127 at city
    set-up `0x14A30`). Updated when X-COM learns something (a building attacked by a hostile,
    an offer screen, ...). The organisation screen uses it for the "formerly allied with ..."
    lines (37.96-37.106).
- X-COM's own row ([0][*]) is a mirror: `0x5F7E0` copies every org's attitude to X-COM into
  X-COM's attitude to that org and forces X-COM <-> Aliens to -100. It runs after every relation
  change that involves X-COM and at the end of every after-battle step.
- Attitude bands (`0x940E0`): 127 unknown; > 74 allied; > 24 friendly; > -25 neutral; > -50
  unfriendly; otherwise hostile. "Hostile" tests everywhere use `0x92270`: relation <= -50
  (threshold byte `0x1277E4` = -50). "Allied" tests use `0x922B0`: relation >= 75 (`0x1277E5`).
- Run-time organisation records: pointer `0x17FB4C`, stride 0x1B6. They start with the 18-byte
  data record of the executable (table `0xDFDC4`, 28 x 18; OpenApoc's `OrganisationData`):
  +0 type, +2 raiding strength (u32), +6 tech level, +7 average guards, +8 funds, +0xC weekly
  income, +0x10 rebuilding rate. +0x11 = taken over by the aliens, +0x12 = "fleet strength"
  (section 6.3).
- Organisation vehicle stocks: u16 [28][34] at `0x170EC0` (0x44 bytes per organisation). Only
  armed vehicles that are flying in the city exist as vehicle records (80 at `0x160FD8`, stride
  0x276); parked ones are just a count here.

Data tables named below (VA, then file offset v1.0 / GOG):

| VA | v1.0 file | GOG file | Layout | Contents |
|---|---|---|---|---|
| `0xDFDC4` | 0x141468 | 0x142268 | 28 x 18 bytes | Organisation data (OpenApoc offset 1315944) |
| `0x12799C` | 0x189040 | 0x189E40 | i32 [28][28] | Starting relations (OpenApoc offset 1609792) |
| `0x127804` | 0x188EA8 | 0x189CA8 | i32 [28] | Purchase budget share, percent (OpenApoc's "vehicle park" offset 1609384 reads this) |
| `0x127874` | 0x188F18 | 0x189D18 | i32 [20] | Vehicle types to buy, all organisations but Megapol |
| `0x1278C4` | 0x188F68 | 0x189D68 | i32 [20] | Vehicle types to buy, Megapol |
| `0x127914` | 0x188FB8 | 0x189DB8 | i32 [34] | Stock cap per vehicle type |
| `0x1277A8` | 0x188E4C | 0x189C4C | i8 [3][10] | Event table, aggressive organisations |
| `0x1277C6` | 0x188E6A | 0x189C6A | i8 [3][10] | Event table, all other organisations |
| `0x784A0` | code segment | | i32 [4] | Applicant caps 100, 50, 50, 50 (constant inside the code) |
| `0x12C50C` | 0x18DBB0 | 0x18E9B0 | 34 x 22 | Market: vehicles |
| `0x12C7F8` | 0x18DE9C | 0x18EC9C | 49 x 22 | Market: vehicle equipment |
| `0x12CC30` | 0x18E2D4 | 0x18F0D4 | 59 x 22 | Market: vehicle ammunition |
| `0x12D144` | 0x18E7E8 | 0x18F5E8 | 87 x 22 | Market: agent equipment |

Market record (OpenApoc's `EconomyData`): +0 u16 week available, +2 u32 base price, +6 u16 minimum
stock, +8 u16 maximum stock, +0xA u32 current price, +0xE u32 stock, +0x12 u32 a running total of
stock changes ("last stock" in OpenApoc).

## 1. Organisation events (question 1)

### 1.1 Daily planner `0x92550`

Called once a day from the facility/day step (`0x6BC00`). For each organisation s = 2..26 and each
target c = 0..26 except the Aliens:

1. **Own strength A.** The organisation's main building: the first building it owns whose
   +0xC9 byte is set (`0x92460` with flag `0x1277E8`). If it has none, a random building it owns.
   No organisation 2..26 ever has one (see below), so it is always a random building.
   A = (that building's current workforce +0xC2 / 100, integer) x guards² (org +7). An
   organisation with no building at all uses its raiding strength (+2) / 100 instead of the
   workforce term. Computed once per s.
2. Skip c unless s is hostile to c (relation[s][c] <= -50) and c owns at least one building.
   **Target strength B** = (workforce of a random building of c / 100) x guards of c ².
   Integer division: any building with fewer than 100 workers counts 0.
3. **Roll.** Needs a free slot in the 10-slot event queue (`0x13E280`, 8 bytes each: attacker,
   kind, target, timer). With drop = max(1, relation-at-last-check[s][c] - relation[s][c]), the
   event happens when drop > random(counter). The counter (`0x1277A4`, saved in the save game,
   0 at new game) is set to 80 - 2d after every success and decreases by 1 after every failure
   (also when the queue was full). For targets other than X-COM "last check" is the new-game
   value; for X-COM it is the value at that organisation's last hourly check.
4. **Row:** 0 when A < B; 2 when A > 2B (never for Megapol); otherwise 1.
5. **Column 0..9** from `0x636D0(9, 3)`: the sum of three random(9) draws minus
   trunc((4 - d) x 9 / 4) (9, 6, 4, 2, 0 for d = 0..4), redrawn until it lies in 0..9. Easy
   difficulties centre on the middle columns; Superhuman pushes towards column 9.
6. **Table:** `0x1277A8` ("aggressive") for Megapol, Psyke, Diablo, Osiron and any organisation
   under alien control; `0x1277C6` for the rest.

   | Table / row | columns 0..9 |
   |---|---|
   | aggressive 0 | 9 8 9 8 9 8 1 2 6 2 |
   | aggressive 1 | 9 8 1 6 9 1 1 2 2 3 |
   | aggressive 2 | 8 9 1 6 2 2 2 3 6 6 |
   | normal 0 | 9 9 9 9 8 8 9 8 9 2 |
   | normal 1 | 9 9 8 9 8 9 8 8 8 2 |
   | normal 2 | 9 8 9 9 9 8 8 1 1 2 |

   The resulting chances per difficulty (for example normal
   table row 1 at d = 2: incite 58 %, treaty 26 %, raid 16 %).
7. **Queued event** (kind value from the table): 1 attack, 2 raid, 3 storm and 6 illegal flyers
   take a random building of c as target; 8 (incite) takes c itself; 9 (treaty) takes c only when
   c is also hostile to s, otherwise nothing is queued. Kinds 4, 5, 7 and 10 do not occur in the
   tables (7 would need a building of s and target another random building of c; its effect is
   empty). Timer = random(240) + 10 five-minute steps (50 minutes to about 21 hours).

### 1.2 Five-minute queue `0x92970`

Runs only in the human city. Each slot's timer counts down; at 0 the event fires and the slot is
freed. o below is the owner of the target building, a the attacker.

| Kind | Name | Effect |
|---|---|---|
| 1 | Attack | Nothing if o is X-COM. Otherwise log "Organization attacked: o  Attacked by: a" at the building; relation[o][a] -5 (with ripple, section 4); relation[a][o] +2 (raw add, no clamp, no ripple). No damage is done. |
| 2 | Raid | If the building holds an X-COM base: a base raid by a is queued (`0x127798` = 1, building `0x12779C`, attacker `0x1277A0`; started by the per-minute step `0x9A420` as a base defence); the -25 relation change it attempts is a no-op because o is X-COM. Else, if o is X-COM, nothing. Else log "Organization raided: o  Raided by: a"; relation[o][a] -15 (ripple); relation[a][o] +7 (raw). |
| 3 | Storm | As raid, with "Organization stormed: ... Stormed by:", -25 (ripple) and +12 (raw). |
| 6 | Illegal flyers | Two passes; each launches the first vehicle type (index order) that flies (type +2 = 1), is armed (aggressiveness +0x42 > 0) and of which a has more than one in stock, from a random building of a, named "Illegal vehicle" (37.91), mission type 1, 10 legs, the event's building as target (detail in vehicle-ai-spec section 8). If at least one flew and the last one launched is not a police hovercar: message type 15 "An illegal flyer has been detected." on that vehicle; at a game speed above 6 the speed drops (`0x50A80`). No relation change. |
| 8 | Incite | Finds w, the organisation a likes least (minimum of relation[a][*], ties keep the lower index, starting with the Aliens). Nothing if w = a. If c likes a more than it likes w (relation[c][a] > relation[c][w]): relation[c][w] -25 with ripple. No message. Against X-COM it does nothing (X-COM's row cannot be changed). |
| 9 | Treaty | Only when neither side is X-COM or the Aliens. Log "Treaty signed: c, a". relation[c][a] += (-50 - relation[a][c]) with ripple; then if relation[a][c] <= -50 it is set to -45. |

The queued base raid (settled 2026-12-25): one slot, not saved; a later raid or storm on a base
overwrites it. The per-minute step (`0x4A940`, run by the clock `0x4AB30` at GOG `0x4AD71`, and
only while the human city is the current one) calls `0x9A420` first, before the five-minute step
that fires the queue. `0x9A420` clears the slot and starts the battle at the building, kind 5, with
the queued attacker (`0xACB00`); with nobody in the base to fight (wave-targets-spec.md 2.3,
`0xB3B30`) the base is lost at once with a message instead. So a raid fired by the queue starts at
the next minute. (A day-skip path at GOG `0x11C35` calls `0x9A420` right after the minute step, in
the same tick; it is rare and changes only the delay.)

Paying a bribe or a settlement (section 3) removes every queued event of that organisation aimed
at X-COM (`0x970F0`: kinds 1-7 by the target building's owner, 8-10 by the target org).

Against X-COM only three things matter: raids and storms that hit a building with a base (base
defence), illegal flyers, and nothing else (attack, incite and treaty are no-ops or excluded).

**Building +0xC9, the "main building" flag** (settled 2026-12-24): the high byte of the owner word
in the `.bld` files, 0 in every building of `CITYMAP1..5.BLD` and `ALBUILD.BLD`. The program sets it
only on X-COM's first base at new game (`0x15766`) and clears it when a base is bought (`0x66B76`)
or lost (`0xB3E29`); a developer editor can toggle it (`0x24D77`). Besides the planner it is read
when a person is created (`0x7946B`, `0x794AC`): the person's first home is the organisation's
flagged building. So only X-COM ever has a main building.

**Confidence/open:** sure (disassembly, both dispatch tables decoded).

**Fixed (119bc98d)**, except the headquarters (OpenApoc has no headquarters flag, so the source is a random building of the organisation) and the raiding-strength fallback for an organisation without buildings (it plans nothing). The base raid is **fixed** too: `RaidMission::execute` (organisation.cpp:1160-1165) queues it
with `GameState::queueBaseRaid` (gamestate.cpp:1576-1582), one raid at a time, not saved; the city
update starts it at the next minute boundary while the human city is current
(gamestate.cpp:1882-1892), through `Base::startDefence`, which loses a base with nobody to defend
it (counting agents in craft parked there) and otherwise starts the base defence. Test
`test_og_wave_targets` (`checkRaid`). Before: **OpenApoc** (`Organisation::setRaidMissions`, `RaidMission::execute`): the same timer,
counter and drop rule; differences: source building random (original: headquarters first), no
/100 truncation, its own probability tables with a "None" outcome (the original always picks a
kind), no incite event, no 10-slot limit, "militarized" covers the same four organisations but not
alien-controlled ones, an attack on an X-COM building still changes relations and posts, treaty
sets both sides to -50 (original: c's attitude moves by -50 - a's attitude, a's attitude to -45),
victim changes without ripple, and the base raid destroys an empty base at once (original queues a
base defence that the per-minute step starts).

## 2. D, the after-battle damage measure (question 2)

D is field +0xA4 of the scenario block (UFO2P `0x244090`, TACP `0x1ED338`). UFO2P sets it to 0
when writing the scenario (`0xB0B90`); the battle program adds 1 each time a map part (ground,
wall or scenery) is damaged into its next state (`TACP 0x627C0`) and each time a part is removed
(`TACP 0x86CA0`). So **D = number of map parts damaged or destroyed during the battle.**

After the battle (`0xB3FA0`):

- Building battle in the human city (scenario 1, and scenario 4 = X-COM's "Raid building"):
  the building owner pays 50 x D from its funds (quirk: the new balance is kept unless it is
  exactly 0, so balances may go negative). If the owner is not X-COM its attitude to X-COM
  changes with ripple by: D <= 50: 0; 51..250: -(D - 50) / 20 (0..-10); above 250:
  -10 - (D - 250) / 50, at most -50 (from D = 2250). The building's alien status is cleared.
- Base defence won: X-COM pays 50 x D. Lost: the base is lost (`0xB3DE0`).
- Alien-dimension building won: see section 10; no D cost.

**What D counts in the battle program** (settled 2026-12-24). The block travels as a file: TACP
reads `scenario/scenario.dat` (`0x1406C`) and writes it back as `scenario/scenarir.dat`
(`0x15AB8`), which UFO2P reads (`0xB2A60`). `0x627C0` adds 1 whenever a part of a tile (ground,
left wall, right wall, feature) turns into its damaged form; a damaged form of 0 means the part is
gone. It is reached from:

- Damage (`0x62B80`): damage x the damage type's terrain percent / 100; nothing if that is below
  the part's constitution or the constitution is 255 (indestructible); otherwise +1, and +1 more if
  what is left is at least the damaged form's constitution, so one hit counts at most 2. Projectile
  hits (`0x5DE6F`), blasts (`0x7C9C0`, every part of each tile in the blast) and falling debris
  (`0x84400`) all damage through it.
- Fire (`0x7A6B0`): +1 when the fire reaches the burning part's burn time.
- Four special features of the alien buildings of function 9 (types 0x4C, 0x4D, 0x4E, 0x8A) clear
  their whole tile stack at once (`0x256D0`), +1.
- Collapse (`0x86CA0`, at `0x86FAA`): +1 for each part removed for lack of support, cascading.

Who caused the damage is not checked: any side, any cause. So D is the number of damage steps and
collapses, not of distinct parts.

**Confidence/open:** sure.

**Fixed (119bc98d):** OpenApoc counts each `BattleMapPart::die` once the battle has begun. Not done: the balance quirk and clearing the building's alien status. Before: no after-battle cost or relation change from damage.

## 3. Bribes, settlements and alliances (question 3)

### 3.1 Hourly bribe offer `0x97170`

One organisation per hour, index `0x127998` cycling 0..26 (so each is checked every 27 hours). For
organisation i, with r = relation[i][X-COM] and L = relation-at-last-check[i][X-COM]:

- Offered when L - r > 15 (r fell by more than 15 since i's last check), r < 25, i is not under
  alien control, i is not the Aliens, and random(100) > 10 x (d + 1).
- Cost = max(1, trunc(-r / 2)) x (d + 1) x (F / 10) / 100 + 1000 d + 1000 + random(2000 d + 4000),
  with F = |funds of i| clamped to 1,000..400,000 (integer steps in that order).
- Screen `ufodata/dip_rift.pcx`: title "DIPLOMATIC RIFT" (37.142), date, the organisation's name,
  the text "We are unhappy with the recent activity of your organization and request
  compensation to restore normal diplomatic relations. If you do not comply your craft and Agents
  may be subject to hostile actions." (string at `0xF35EA`), "Pay: $ cost ?", a "Pay
  organization" button (22.127) and two closing buttons (Escape, Enter). Only "Pay organization"
  pays. Too little money: "Not enough money" / "You cannot afford to pay off this
  organization." (19.14, 20.14).
- Paying: r < 0 becomes 0, otherwise r + 25 (no cap needed, r < 25); X-COM's attitude to i is set
  to 0 if negative; cost moves from X-COM to i; i's queued events against X-COM are cancelled.
  Plain writes: no ripple.
- In every case (offered or not) L is then set to the current r and the index moves on.

### 3.2 Improve relations ("OFFER CASH SETTLEMENT", `0x977F0`)

From the organisation screen's "Offer settlement" (38.158). The step is the smallest multiple of
5 that moves r into the next band up (0 when already allied). Price = step x (d + 1) x (F / 10) /
100 + 3000 d + 5000 (the bribe's formula with the random term at its maximum and the steps in
place of -r / 2). Text "It will cost: $price to improve relations to: band". Not offered (price
set above X-COM's funds) when i is under alien control (22.119) or allied with the Aliens
(relation[i][Aliens] >= 75; 22.120 "Whilst X-COM continue to oppose our Alien friends ...");
allied with X-COM shows 22.118. Paying: r += step (capped at 100), X-COM's attitude raised to r
if lower, money moved, i's queued events against X-COM cancelled; the screen stays open for the
next step.

### 3.3 Daily alliance offer `0x97E80`

From the day loop (`0x105D0`), for i = 0..26. Conditions:

- r rose by more than 15 since i's last hourly check (r - L > 15), **or** more than two
  organisations are hostile to both X-COM and i (`0x98090`: count of s with relation[X-COM][s]
  <= -50 and relation[i][s] <= -50);
- and r > 24 (friendly) and r < 75 (not yet allied);
- and i has a living leader: an agent record (`0x144918`, 180 x 0xCE) with +0x21 = i, role +0x22
  = 6, in use (+0x7D != -1) and +0x20 = 0 (`0x7AD00`).

Yes/No dialog titled "Diplomacy" (37.93): "An alliance with X-COM has been requested by: <leader's
name>, <organisation>". Yes: relation[i][X-COM] and relation[X-COM][i] = 100 (both also marked
known). No: nothing. The check does not update L, so with the shared-enemies condition the offer
comes back every day until accepted or the conditions change.

### 3.4 `0x98100` (the "rift step")

Called after an accepted alliance with (X-COM, i). It changes no relation: for every organisation
s that both X-COM and i are hostile to, it copies relation[X-COM][s] and relation[i][s] into the
known table, so the common enemies show up on the organisation screen.

**Confidence/open:** sure. Settled 2026-12-24: the person's +0x22 is a rank, 5 or more a VIP (the
UFOpaedia's VIP list, 'VIPTTL', shows non-X-COM people of rank 5 or more, `0x89240`) and 6 the
organisation's leader, who also travels by vehicle type 11 instead of 25 (`0x7A890`). `0x7AD00`
tests only in use, organisation and rank 6; it does not test +0x20. +0x20 is an alien subversion
count, raised only by `0x7AE80`, which nothing calls; its takeover test (`0x7AD50`) is dead with it.

The leader test has one other user, a building auction (`0x94F70`, strings 37.110-37.129:
"Bidding", "Building up for auction:", "Going...", "Gone!!", "Sold!", "No buyers"), in which an
organisation stays in the bidding while its leader's +0xC3 x 10 beats its roll. Nothing calls the
auction (no call, jump or stored pointer to it, and its strings are used nowhere else); X-COM's
base purchase is a separate path (`0x66B3A`). An unused feature, not a difference.

**Finding (2026-12-23): the alliance offer never fires in practice.** The leader test looks for a
person record with role 6. Records are created by one routine (`0x79350`), whose role parameter is
0 at all twelve call sites (recruits, new-game staff, hybrids, androids). After a battle, a person's
role is copied from its battle unit only for X-COM's own staff (`0xB2F84`). No instruction writes 6
to the role byte. So no organisation ever has a living leader, and the offer is never made. OpenApoc
keeps having no alliance offer.

**Fixed (2a4143b4):** the hourly check in turn (OpenApoc's turn order is that of the organisation ids, not the original's indices), the cost with |funds|, settlements in steps of 5, cancelling queued events, and the "not enough money" reply. Before: **OpenApoc** bribe roll daily for every organisation with a daily delta; cost formula equal
except |funds| (OpenApoc uses the signed balance) and the "relation > 25" cut-off (original r < 25,
so 25 is excluded too). `costOfBribeBy` raises exactly to the band edge (original: steps of 5,
which overshoots, e.g. -60 needs +15 because -50 is still hostile), and its band edges are
different (section 4). No alliance offer at all. The spec's draft "accepting sours its enemies" is
wrong: accepting only reveals shared enemies.

## 4. Relation change per cause (question 4)

**Routine `0x5F830(a, b, change)`:** relation[a][b] += change, clamped to -100..100. Nothing
happens when a is X-COM, when a = b, or when b is the Aliens and a is the Cult of Sirius or under
alien control. **Ripple** (human city only): for every s other than a, b and X-COM (and other than
the Cult when b is the Aliens; the alien-control test wrongly looks at a, not s):
relation[s][b] += trunc(h x change / 100), h = trunc(relation[s][a] / 2), halved again (towards
zero) if negative. The ripple is dropped (not clamped) for s when the result would reach -100 or
100. Then X-COM's row is mirrored if a or b is X-COM.

Call sites:

| Where | Cause | Change |
|---|---|---|
| `0x5592E` | A projectile destroys a vehicle | victim's owner -> shooter's owner -10 (owners differ, shooter still exists) |
| `0x55947` | same | shooter's owner -> victim's owner +2 (shooter not X-COM) |
| `0x5802A` | A projectile brings a vehicle below its crash threshold (first time) | victim's owner -> shooter's owner -20 |
| `0x56226` | Deliberate attack on a building (shooter ordered to attack this building, or X-COM's selected craft in attack-building mode): tile destroyed | owner -> attacker -25; then attacker -> owner +5 raw when attacker is not X-COM/Aliens and below 95 |
| `0x56287` | Deliberate attack, tile only damaged; or accidental hit that destroys a tile | owner -> attacker -5 |
| `0x41A66` | Overspawn smashes into a building | owner -> Aliens -25 |
| `0xB5014` | X-COM investigates a human-city building that has no aliens (battle kind 0, at battle start) | owner -> X-COM -(5 + d) |
| `0xB4183`, `0xB4437` | After a building battle or raid in the human city | owner -> X-COM by D (section 2) |
| `0xB4075` | Food Chamber won | Mutant Alliance -> Aliens -50 (section 10) |
| `0x92970` (7 sites) | Organisation events | section 1.2 |

Direct writes (no ripple): an organisation not hostile to X-COM whose projectile hits an X-COM
vehicle makes X-COM's attitude to it -50 (`0x55A78`; the next mirror overwrites it); X-COM's
"Raid building" set-up (battle kinds 3 and 4, in `0xACDC0`) sets the owner's attitude to X-COM to -60
when higher; alien takeover (`0x6FE10`): Aliens <-> org 100, org <-> X-COM -100, org <-> every
other alien-controlled org 90; bribes, settlements, alliances (section 3); the event raw adds; and
the organisation screen's attitude button (`0x93741`) cycles X-COM's own stance 100 -> -100 ->
-49 -> 0 -> 50 -> 100 (overwritten by the next mirror).

An ordinary hit on a vehicle that neither destroys nor downs it changes no relation.

**Confidence/open:** sure for the amounts; "deliberate" is the shooter-order test just before `0x56170` in `0x54990`.
Battle kind 4 (settled 2026-12-24) never occurs: it comes only from `0xACB00` (`0xACC08`), when
X-COM investigates a building whose status byte (per-building array at `[0x170EBC]`, 10 bytes each)
is 3, but only 0 and 2 are ever written there (2 by the alien sighting `0x6F9B0`). Its unused
set-up would drop the stored organisation's attitude to X-COM to -60 and play an ordinary building
battle.

**X-COM's raid (settled 2026-12-24).** The building screen's Raid button (`0x717E1`) starts battle
kind 3 for a building of an organisation in the human city (kind 0 in the alien city;
`0x718B8`-`0x718DA`). Its set-up (`0xACDC0`) drops the owner's attitude to X-COM to -60 if it was
higher, in the current table and in X-COM's last-known view (`0x16F078`), with no ripple; the
mirror then copies it into X-COM's row. **Fixed:** `Organisation::raidedByPlayer`, called when the
raid starts unless the `RaidHostileAction` mod (owner to -100) is on. OpenApoc has no last-known
view table.

**Fixed (2a4143b4).** The "deliberate" test is OpenApoc's: manual fire, or an attack-building order (any building). The +2 back on a destroyed vehicle is from the attacker's owner. Before: **OpenApoc** bands differ at the edges (OpenApoc: hostile below -50, unfriendly below -25;
original: hostile at -50 and below, unfriendly at -25 and below), so an organisation at exactly
-50 is not hostile in OpenApoc. Vehicle downed: -5 if already hostile else -30
(`vehicle.cpp:2029`); original -20 when downed, -10 more (+2 back) when destroyed. Scenery: -5 per
hit, -20 when destroyed (`scenery.cpp:1170`); original -5/-25 for deliberate attacks, 0/-5 for
accidental hits. Investigation without aliens: -(5 + d) without ripple (original with ripple). The
ripple itself matches but lacks the Cult/alien-control exception, and OpenApoc lets X-COM's own
row be changed before mirroring.

## 5. New-game relation spread `0x99710` (question 5)

For a = 1..26 and b = 0..26 (X-COM's row and the civilians untouched): v = starting relation
(`0x12799C`); entries equal to 100 are copied unchanged. Otherwise:

1. v += random(20) - 10 (-10..+10).
2. If d > 0: towards X-COM (b = 0) v += 10 - 5d (+5, 0, -5, -10 for d = 1..4; Beginner gets
   nothing, less than Easy); towards others: if v > 0, v += random(3d); else, unless b is the
   Aliens, v -= random(5d).
3. Clamp to -100..100 and store in both the current and the last-check table.

X-COM's row keeps the table values (100, -100, 75, 75, -30, 0, ...) until the first mirror.
The starting table is at `0x12799C` (v1.0 file offset `0x189040`).

**Confidence/open:** sure.

**Fixed (2a4143b4).** Before: **OpenApoc** (`gamestate.cpp:667-715`) applied the difficulty step first and the ±10 after,
and treats 0 as positive (original: the sign test is on the jittered value and 0 is worsened).

## 6. Organisation vehicle purchases `0x967E0` (question 6)

Hourly (and twice at new game). For each organisation s = 2..26:

1. h = 2 x (number of organisations j = 0..26, j != s, j != Aliens, that s is hostile to).
2. Budget = funds x (share[s] + h) / 100; funds -= budget. Share (`0x127804`): Government 0,
   Megapol 55, Cult 30, Marsec 10, Superdynamics 2, General Metro 2, Cyberweb 6, Transtellar 3,
   Solmine 5, Sensovision 4, Lifetree 5, Nutrivend 2, Evonet, Sanctuary, Nanotech, Energen,
   Synthemesh, Gravball 4, Psyke, Diablo, Osiron 60, S.E.L.F. 20, Mutant Alliance 20,
   Extropians 5, Technocrats 5. Negative funds give a negative budget and buy nothing.
3. 50 picks: type = list[random(19)], Megapol's list `0x1278C4` (police hovercar x6, Griffon x3,
   police car x5, Valkyrie x3, Hawk x3), everyone else `0x127874` (Phoenix x7, hoverbike x3,
   Valkyrie x5, Hawk x5). Bought when stock < cap and current market price <= budget: stock + 1,
   budget -= price. The market's own stock is not touched.
4. Caps (`0x127914`): police hovercar 15, Phoenix 7, hoverbike 4, Valkyrie 4, Hawk 2, police
   car 15, Stormdog 4, Wolfhound 2, Blazer 2, Griffon 1, all others 0.
5. The rest of the budget goes back to funds.

Then **fleet strength** (+0x12) of every organisation but the Aliens = sum of aggressiveness of
its vehicles in the city + sum over types of aggressiveness x stock (user not traced).

City set-up (`0x922F0`) gives Megapol 5 police hovercars and 5 police cars, and Psyke, Diablo and
Osiron 3 Stormdogs and 1 Valkyrie each. Armed non-X-COM vehicles that arrive home go back into
stock (`0x5F460`/`0x5F5E0`); unarmed traffic is simply removed.

**Confidence/open:** sure. The fleet strength has no gameplay reader (settled 2026-12-24): besides
city set-up (`0x15233`) and the hourly purchases, only the developer "ORGANISATION DATA" editor
(`0x22A90`) touches it, so OpenApoc is right not to keep it.

**Fixed (119bc98d):** `Organisation::purchaseVehicles`, hourly and twice at new game after the starting fleets. OpenApoc's vehicles are real objects, so a stock is all of an organisation's vehicles of the type in the city, parked or flying. Its unarmed park (service vehicles, Transtellar's transport) is still topped up daily for free. The fleet strength is not kept. Before: **OpenApoc** vehicles are real objects topped up daily to a park size with no money spent
(`updateVehicleAgentPark`); no budget, share, list or cap.

## 7. Police replacement `0x10390` (question 7)

Counters `0x183A70` (police hovercars) and `0x183A6E` (police cars), each raised by 1 (up to 5)
whenever a Megapol vehicle of that type is removed from the city (`0x58040`): destroyed, or an
armed vehicle landing home (`0x5F460`, which also puts it back in stock). About 40 other callers
of `0x58040` were not each checked, so other removals may raise the counter too. New game adds
3 to each and runs the routine once.

Hourly, for each pending hovercar: if Megapol has more than 10 flying vehicles in the city, the
whole hovercar counter is cleared and the loop stops; otherwise, if the stock is not empty, one is
taken from stock (taken even if the launch then fails) and created at a random building of the
whole city (Megapol only needs to own a building), with profile 6. The counter drops by the
number launched; without stock the entries wait. Police cars work the same with Megapol's road
vehicles (more than 10 clears the counter), and each new car is sent to a random building; one
that gets no route is removed again.

**Confidence/open:** sure.

**Fixed (119bc98d):** `GameState::updatePoliceReplacement`. A loss counts when a Megapol police vehicle is destroyed; landing home is not a loss, because OpenApoc keeps parked vehicles as objects. A relaunched vehicle leaves its own building for a random Megapol building; the original creates it at a random building of the city. Before: none.

## 8. Recruits `0x7A5D0` (question 8)

Daily. Staff types (record +0x23): 0 agents, 1-3 the three scientist kinds. Applicants are person
records in use with +0x21 (former organisation) != X-COM and the applicant flag +0xB0 set.

1. Leavers: for each type, random(applicants / 3 + 1) of that type leave (the first ones in record
   order).
2. Arrivals: per type, min(random(3), cap - (X-COM staff + applicants of that type)), caps 100
   agents and 50 per scientist kind. Each is created with the type index as agent type and a
   random former organisation 2..22.
3. If the Mutant Alliance's attitude to X-COM is >= 0: min(random(1), 100 - agent total) hybrids
   (agent type 15, organisation 24); if S.E.L.F.'s is >= 0, the same for androids (agent type 14,
   organisation 23). Both count as agents.

**Confidence/open:** sure; the agent-type numbers 14/15 come from the code and the "(Android)"
naming, not from the type table itself.

**Fixed (119bc98d):** `GameState::updateApplicants`. The recruit screen now lists every applicant of the staff types, whatever their organisation. Before: **OpenApoc** (`updateHirableAgents`) had a 33 % daily leave chance per applicant, arrivals per
organisation scaled by its relation; different.

## 9. Market (question 9)

Weekly, inside `0x946B0` for the four tables (vehicle ammo 59, agent equipment 87, vehicle
equipment 49, vehicles 34):

- **Restock** `0x96AB0`: when 0 < week available <= current week: stock = random((min + max) / 2
  + stock) clamped to min..max; the running total +0x12 grows by the change. Then, whenever stock
  > 0 and min = 0 (items without a minimum, e.g. sold alien goods): stock -= stock / 8, and with
  r = random(100): r > 40 -> stock -= stock / 5; r > 70 -> another stock -= stock / 3. Items with
  week 0 are never restocked, only decay.
- **Price** `0x96C10`: week 0: drops by random(2) + 3 % when stock >= max / 2, random(5) + 5 %
  when >= max, random(5) + 10 % when >= 2 max. Otherwise, when min >= 1: mid = (min + max) / 2;
  below mid the price rises by min(3, mid - stock) %, above it falls by min(3, stock - mid) %.
  Always kept within base / 2 .. 2 x base.
- New game (`0x15B50`, at city set-up and again at the end of new-game set-up): price = base,
  stock 0, running total 0, one restock.

**Announcement** `0x96D30` (weekly, after the economy and UFO production): every agent item,
vehicle item and vehicle whose week available equals the new week number and whose maximum stock
is positive (and min <= max; ammunition that belongs to a weapon is skipped) is listed as "name
(manufacturer)". Pages of 18 lines: dialog "Market Announcement" (37.402), "The following items
have come on to the market and can now be purchased, subject to availability:" (37.403), OK.
Shown only when the list is not empty. Vehicle ammunition is never announced.

The 59-record ammunition table (`0x12CC30`, v1.0 file 0x18E2D4, GOG 0x18F0D4): only records 0-14
hold data; 15-58 are all zero. OpenApoc's extractor reads exactly those 15, so nothing is lost.

**Confidence/open:** sure.

**Fixed (119bc98d):** `EconomyInfo::update` follows the rules above, the market starts over at new game, and the announcement is shown. Before: **OpenApoc** (`EconomyInfo::update`): restock and pricing exist (not compared rule by rule
here); new items are logged, not announced.

## 10. Mutant Alliance release (question 10)

After-battle step `0xB3FA0`, alien dimension, battle won, building function 2 (Food Chamber):
the Mutant Alliance's alien-control flag is cleared; its attitude to X-COM is raised to 100 if
lower and X-COM's to it copied; its attitude to the Aliens drops by 50 with ripple, then is
forced to -100; its infiltration value (`0x1409C8`) is set to 0. Function 7 (Control Chamber)
sets `0xF3C78` = 1 (`0xB409E`): the aliens' all-out attack below.

**Confidence/open:** sure.

**Fixed (119bc98d).** Before: missing.

### 10.1 The all-out attack after the Control Chamber (settled 2026-12-24)

The earlier "no reader found" was wrong: the flag has six readers in the incursion code, and it is
saved with the game (`0xA4811` / `0xA563A`; not passed to the battle program).

- At the next incursion (the incursion timer is not shortened), the planner (`0x6D000`) calls
  `0x709D0` instead of choosing a wave: it deals up to 20 UFOs round robin over UFO types 1 to 9
  (never the probe), each type only while its count stays below the alien dimension's stock of that
  type (`0x143D40`). With fewer than 10, the flag is cleared and a normal wave runs instead.
- Otherwise no normal wave comes. The launcher (`0x6D3F0`) sends the UFOs out one at a time, the
  lowest type left first, each from a random one of the three gates (`0xF3C84`, `random(2)`, wave-targets-spec.md S2), with behaviour
  profile 9 (looks for targets, keeps 8 tiles, fires, vehicle mission type 4); a type-9 UFO gets
  profile 10, the Overspawn drop, half the time (random(100) > 50). Each gets 20 legs, flight
  radius 50 around the centre of the city and no escort (`0x6DAA0`); the stock is not lowered.
- Mission type 4 picks its target building at launch (`0x70AD0`): starting from a random building,
  the first whose owner the aliens are not allied with (attitude below 75) and do not control, and
  which is not destroyed (vehicle-ai-spec.md 11). It flies around the building and fires at it
  like mission type 1; when the building is destroyed it takes a new target the same way, and it
  never takes one otherwise (vehicle-ai-spec.md 7, "Fire at a building").
- When all have launched the flag is cleared. `0xF3C7C` is set to 1 at the start and never read;
  `0x70C40`, which would also set the flag, is called by nothing.

So winning the Control Chamber brings the aliens' biggest raid of the game, against the buildings
of the organisations they do not hold.

**Fixed (2026-12-24):** `GameState::alienAllOutAttack` (saved) is set by the Control Chamber win;
at the next incursion `GameState::allOutAttack` deals the UFOs as above, makes them on top of the
alien dimension's fleet (OpenApoc's stock is the UFOs in the alien city, which stays as it is) and
sends them through the gates, half a second apart like every wave, with profile 9 (or the
Overspawn drop), 20 legs, radius 50 around the centre and a target from
`VehicleAI::alienTargetBuilding`. Checked in the game: 20 UFOs arrived, attacked their buildings
until their legs ran out and left for the gates. Test `test_all_out_attack`. Before: the Control
Chamber win did nothing.

**Confidence/open:** high. `0x922B0` is the alliance test (the aliens' attitude to the owner at
least 75, `0x1277E5`); `0x70B70` the destroyed test. The original launches a UFO each pass that
its gate's space is clear (`0x6D9C0`).

## Corrections to the game sequence spec

- 5.5: the alliance offer also fires on "more than two shared enemies", needs r < 75 and a living
  leader, repeats daily, and does not sour anyone; "Improve relations" goes by steps of 5.
- 5.6: per-cause amounts are those of section 4 (no -10 per hit; -25 per destroyed tile only for
  deliberate attacks); events fire after random(240) + 10 five-minute steps, the 80 - 2d is the
  roll counter.
- 5.7: police counters also rise when a hovercar lands home; the "11" counts all Megapol flyers
  (or road vehicles), and hitting it clears the counter.
- 5.9: the 59-record table is vehicle ammunition, not vehicle equipment, and 44 of its records are
  empty.
