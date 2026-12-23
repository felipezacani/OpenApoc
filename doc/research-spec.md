# Research tree: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` SHA-1 `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`),
  2026-12-23. Addresses are GOG addresses unless marked v1.0.
- Checked against CD v1.0 (`UFO2P.EXE` SHA-1 `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`): the
  research table is byte-identical and at the same address; the availability check (v1.0
  `0xAA7A8`) and the item use at the start of research (v1.0 `0xABBBC`) have the same logic and
  constants. Other v1.0 twins: research list `0xA97A8`, hourly progress `0xAAC88`.
- Prompted by the user on 2026-12-23: validate OpenApoc's research tree against the original.

## Summary

- Every topic has three item slots and three topic slots, each combined by its own rule: all,
  any, "(1 and 2) or 3", "(1 or 2) and 3", or never. OpenApoc's extractor reads the slots but not
  the rules, and treats the topic slots as "all" and the item slots as unknown fields.
- About 30 topics have the "never" rule and appear only through game events: winning a UFO
  battle, recovering a Probe or Scout, winning in an alien building, entering the alien dimension,
  destroying the Overspawn. Three more have hard-coded rules (The Alien Life Cycle, The Real Alien
  Threat, Advanced Biochemistry Lab).
- Three topics can never be researched: Advanced Alien Containment, Dimension Destabiliser and
  One way to win.
- Starting work on a topic uses up the items it needs, equipment as well as aliens. A live alien
  leaves its corpse at once. A Brainsucker pod gives a live Brainsucker, and a live Multiworm also
  gives four live Hyperworms.
- Research advances once per game hour by the sum of the assigned scientists' skill.
- The ten alien buildings are opened in a fixed chain; the research before each one grows from
  30,000 to 48,000 man-hours along the chain.

## The topic record (confidence: high)

99 records of 28 bytes at `0xDD7DC`, in the order of OpenApoc's research names. OpenApoc reads them
in `tools/extractors/common/research.h` with the field names in brackets.

| Offset | Size | Field |
|---|---|---|
| +0x00 | u8 | lab size: 0 small, 1 large (`labSize`) |
| +0x01 | u8 | rule for the item slots (`unknown1`) |
| +0x02 | u8 | rule for the topic slots (`unknown2`) |
| +0x03..+0x05 | u8[3] | kind of item in slots 1-3 (`prereqType` and the two bytes of `unknown3`) |
| +0x06 / +0x08 / +0x0A | i16[3] | item in slots 1-3 (`prereq`, `leadsTo1`, `leadsTo2`) |
| +0x0C..+0x10 | i16[3] | topic in slots 1-3, -1 for none (`prereqTech`) |
| +0x12 | u16 | score |
| +0x14 | u32 | man-hours |
| +0x18 | u8 | lab type: 0 biochemistry, 1 quantum physics |
| +0x19 / +0x1A | u8 / u16 | Ufopaedia group / entry |

So `leadsTo1` and `leadsTo2` are not "leads to": they are the second and third required items.

Rules (both kinds of slot): 0 all, 1 any, 2 "(1 and 2) or 3", 3 "(1 or 2) and 3", 4 never.
An empty slot counts as met under "all" and the mixed rules, and does not count under "any".
"Never" for the topic slots makes the topic unavailable whatever the items are; it can still be
opened by the flag below. No topic uses "never" for items, and none uses the mixed rules.

Item kinds: 0 vehicle equipment, 1 soldier equipment, 2 a third store (used by no topic), 3 alien,
0xFF empty slot. Items are counted in the store of the base being viewed.

Alien ids for kind 3 (inferred from the topic each id belongs to; 13 and 28 have confidence
medium): 0 multiworm egg, 1 brainsucker, 2 multiworm, 3 hyperworm, 4 chrysalis, 5 anthropod,
6 skeletoid, 7 spitter, 8 popper, 9 megaspawn, 10 psimorph, 11 queenspawn, 12 micronoid,
13 brainsucker pod, 14 overspawn; 15..29 are the same order dead (28, a dead pod, is used by no
topic). This order differs from the species order of the city tables. The base record keeps two
counts per id (base +0x21E and +0x25A); an alien is present if either is non-zero. What the second
count holds was not identified.

## Per-topic state (confidence: high)

99 records of 10 bytes at `0xDE2B0`, saved with the game:

| Offset | Size | Field |
|---|---|---|
| +0 | u8 | opened by an event (see below): makes the topic available whatever its slots say |
| +1 | i8 | base of the lab working on it |
| +2 | i8 | lab working on it; -1 none, 99 finished |
| +4 | u32 | man-hours done |
| +8 | u8 | complete |

## When a topic is available (`0xAB240`, confidence: high)

A topic is available when its item slots meet their rule and its topic slots meet theirs, or its
"opened" flag is set, or a debug flag (`0xE0CA8`, built in 0) is set. Then three topics are
overridden:

- The Alien Life Cycle (37) is also available once Multiworm Autopsy, Multiworm, Hyperworm Autopsy,
  Hyperworm, Chrysalis Autopsy, Chrysalis (12-17) and The Alien Genetic Structure (36) are all
  complete.
- The Real Alien Threat (38) is available once the 24 topics from Brainsucker Autopsy to Micronoid
  (8-31) are all complete.
- Advanced Biochemistry Lab (44) is available once any of the 27 topics from Brainsucker Pods to
  Queenspawn (7-33) is complete.

All three have "never" as their table rule, so these overrides are the only way to them.

## The research list (`0xAA2A0`, confidence: high)

For a biochemistry or physics lab the list shows, from topics of the lab's type that are not
complete: the topic this lab works on; topics another lab works on (marked, not selectable);
available topics that need a large lab when this one is small (marked); and every other topic
that is available or already has man-hours done (so a started topic stays listed after its items
are gone). Completed topics of that type follow at the end.

## Starting work: items are used up (`0xAC610`, confidence: high)

When a topic has a lab, no man-hours yet, and a scientist assigned to that lab at that base, the
items are taken from that base's store, once (the man-hours are then set to 1):

- "all": one of every item listed;
- "any": one of the first listed item in store;
- "(1 and 2) or 3": items 1 and 2 if both are in store, else item 3;
- "(1 or 2) and 3": used by no topic, not checked.

Equipment is used up too (the Disruptor Gun researched is gone). Aliens are taken from the second
count first. For each live species that was used up, the same count gains one of that species
dead (id + 15), except that a used Brainsucker pod gives a live Brainsucker; a used live Multiworm
also adds four live Hyperworms.

## Progress (`0xAB720`, confidence: high)

Once per game hour, in the hourly work of the clock (`0x4AB30`), which is skipped while `0xD5060`
(the alien dimension is the current city) is non-zero. Every scientist assigned to the lab and
able to work (`0xAB6D0`: at home in that base, in the current city, plus a check not decoded)
adds their biochemistry or quantum physics skill to the topic's man-hours. A debug flag
(`0xE0CC4`) completes topics at once. When man-hours reach the topic's total:

- the topic is complete and its lab is freed;
- completing Advanced Security Station, Advanced Biochemistry Lab, Advanced Quantum Physics Lab,
  Advanced Alien Containment or Advanced Workshop (43-47) allows that facility;
- if item slot 1 holds vehicle or soldier equipment, a per-item flag is cleared (probably the
  item's "not yet researched" state; not followed further);
- the usual message and Ufopaedia offer follow.

## Manufacturing (`0xAB090`, confidence: high)

43 records of 0x32 bytes at `0xDE690`, one per product, in a fixed order (Dimension Probe,
Bio-Transport, Explorer, Retaliator, Annihilator, the vehicle weapons and bombs, the vehicle
devices, the Toxigun and its clips, the Alien Gas weapons, the soldier weapons and devices, then
the five Disruptor armour pieces). +0x00 u8 enabled, +0x02 u32 man-hours, +0x0A u8 topic rule,
+0x0C i16[3] topics, +0x28 i32 cost, +0x30 u8 workshop size. A product can be made when it is
enabled and its topics meet the rule (the same rules as research; every product uses "all").
Record 37 (18,000 man-hours, $1,400) is disabled and has no topics.

## Topics opened by events (confidence: high unless marked)

The "opened" flag is set by:

| Event | Where | Topics |
|---|---|---|
| A UFO battle won | `0xB3FA0`, scenario 3 | Alien Propulsion System, Alien Control System, Alien Energy Source (75-77) and "UFO type N" (78 + UFO type) |
| A crashed Probe or Scout recovered (no battle; UFO types 1 and 2) | `0xACB00` mission kind 1, `0xB3CD0` | "UFO type 1" or "UFO type 2" only |
| A battle won in an alien building | `0xB3FA0` then `0xB52A0` | the building's topic (table below) |
| The alien dimension becomes the current city | `0x6E080` | The Alien Dimension (1) |
| An X-COM vehicle event in `0x3AC90` (confidence: medium, condition not fully decoded; looks like a vehicle passing a gate) | `0x3AC90` | The Alien Dimension (1) |
| The Overspawn (vehicle type 33) destroyed | `0x57A80` | Overspawn Autopsy (34), without a corpse |

Nothing opens Advanced Alien Containment (46), Dimension Destabiliser (60) or One way to win (98),
and their table rule is "never", so they can never be researched. (46 lists Advanced Quantum
Physics Lab as a slot, but the rule makes it unused.) The second "Overspawn Autopsy" record (35) is
the live Overspawn's topic: it needs a live Overspawn, which no event gives.

Dimension Gates (0) and Bio-Transport Module (69) have no requirements and are available from the
start.

### Alien buildings

Records 88-97 are the alien building topics, one per building function: record 88 + function.
A building of function f can be raided when record 88 + f is complete and the building's own
"won" topic is not yet opened (`0x4A1E0`, also `0xB5320`). Winning there opens the next record:

| Order | Building (function) | Needs record (man-hours) | Winning opens |
|---|---|---|---|
| 1 | Sleeping Chamber (4) | 92 (30,000), itself needs The Alien Dimension | 90 |
| 2 | Food Chamber (2) | 90 (32,000) | 94 |
| 3 | Alien Farm (6) | 94 (34,000) | 96 |
| 4 | Maintenance Factory (8) | 96 (36,000) | 88 |
| 5 | Incubator Chamber (0) | 88 (38,000) | 95 |
| 6 | Control Chamber (7) | 95 (40,000) | 89 |
| 7 | Spawning Chamber (1) | 89 (42,000) | 93 |
| 8 | Organic Factory (5) | 93 (44,000) | 91 |
| 9 | Megapod Chamber (3) | 91 (46,000) | 97 |
| 10 | Dimension Gate Generator (9) | 97 (48,000) | - |

The order is also the order of the buildings in `ALBUILD.BLD`. Each record's Ufopaedia entry
(group 8, entry f) describes the building it gives access to.

## Topic rules

Topics not listed need one of their item (the alien, alive or dead, for the alien topics 7-35;
the device or weapon named after the topic for the equipment topics) and, where the table gives
any, all the topics in their slots. Listed are the topics with another rule, and Dimension
Shifter, which OpenApoc hides:

| Topic | Topic rule | Item rule |
|---|---|---|
| The Alien Dimension (1), Alien Propulsion / Control / Energy (75-77), UFO types (78-87), alien buildings except 92 | never | |
| The Alien Genetic Structure (36) | any of Multiworm Egg Autopsy, Multiworm Autopsy, Hyperworm Autopsy | |
| The Alien Life Cycle (37), The Real Alien Threat (38), Advanced Biochemistry Lab (44) | never, with the overrides above | |
| Advanced Security Station (43) | any of Light Disruptor Beam, Medium Disruptor Beam, Disruptor Inversion Bomb | |
| Advanced Quantum Physics Lab (45) | any of Alien Propulsion System, Alien Control System, Alien Energy Source | |
| Advanced Alien Containment (46), Dimension Destabiliser (60), One way to win (98) | never (no event either) | |
| Light Disruptor Beam (62) | | any of Light, Medium, Heavy Disruptor Beam |
| Medium Disruptor Beam (63) | Light Disruptor Beam | any of Medium, Heavy Disruptor Beam |
| Small Disruption Shield (70) | Medium Disruptor Beam | any (one item) |
| Dimension Shifter (74) | Teleporter | the Dimension Shifter |

## Comparison with OpenApoc (2026-12-23, fork master 34a76cbc)

OpenApoc builds the tree from the extracted table (topic slots taken as "all", item slots
ignored) and the hand-written `data/common_patch/gamestate/research.xml`, which adds item needs,
some "any" rules and hidden `RESEARCH_UNLOCK_*` topics completed by events. Man-hours, lab sizes,
lab types and the slot topics come from the table and match. So do: the alien and equipment item
needs; the per-hour skill sum (OpenApoc advances continuously at the same rate); started topics
staying listed; Dimension Gates and Bio-Transport Module at the start; The Real Alien Threat;
facilities allowed by 43-47; the three topics that can never be researched (hidden in OpenApoc);
the alien building order and its Ufopaedia entries; and winning a UFO battle or an alien building
opening its topics.

Differences:

1. **"Any" rules taken as "all".** The Alien Genetic Structure needs all three autopsies in
   OpenApoc, one in the original. Advanced Security Station needs all three disruptor topics,
   one in the original. Advanced Quantum Physics Lab needs all three alien craft topics: the patch
   adds the "any" list but the extracted "all" list stays, so both apply.
2. **Item "any" rules.** OpenApoc's Light Disruptor Beam needs a light beam and its Medium a
   medium beam; the original accepts any of the three, or a medium or heavy one.
3. **Equipment is not used up.** OpenApoc uses up only the aliens; the original also takes the
   weapon or device being researched.
4. **Remains.** OpenApoc adds the corpse when the research completes; the original at the start.
   OpenApoc never gives the four Hyperworms from a Multiworm (the pod's live Brainsucker matches).
5. **Alien building research is scrambled.** OpenApoc pairs the building at position i in
   `ALBUILD.BLD` with record 88 + i, where the original uses 88 + function. The buildings come in
   the same order and with the right Ufopaedia entries, but each step takes another building's
   man-hours and score: Sleeping Chamber 38,000 instead of 30,000, Food Chamber 42,000 instead of
   32,000, Alien Farm 32,000 instead of 34,000, Maintenance Factory 46,000 instead of 36,000,
   Incubator Chamber 30,000 instead of 38,000, Control Chamber 44,000 instead of 40,000, Spawning
   Chamber 34,000 instead of 42,000, Organic Factory 40,000 instead of 44,000, Megapod Chamber
   36,000 instead of 46,000 (Dimension Gate Generator 48,000 in both). OpenApoc also makes the
   first one (`RESEARCH_ALIEN_BUILDING_0`) need The Alien Dimension through the patch.
6. **Probe and Scout recovery.** OpenApoc opens the three alien craft topics with the UFO type;
   the original opens only the UFO type, so the alien craft topics wait for a won UFO battle.
7. **A lost UFO battle** opens the UFO's topics in OpenApoc (`Battle::exitBattle`, mission
   type `UfoRecovery`, no check of the result); the original needs a victory.
8. **The Alien Life Cycle** does not need The Alien Genetic Structure in OpenApoc.
9. **Advanced Biochemistry Lab** does not count Brainsucker Pods in OpenApoc.
10. **Dimension Shifter** is hidden in OpenApoc and has no item need; the original lists it with a
    Dimension Shifter in store and Teleporter complete.
11. **Overspawn Autopsy** needs an Overspawn corpse in OpenApoc, and destroying the Overspawn in
    the city does not give one; the original opens the topic when the Overspawn is destroyed.
12. **Item use timing.** OpenApoc takes the items when the topic is picked; the original when a
    scientist starts on it.
13. **Dimension Missiles.** The original makes the launcher and the missile only once both Dimension
    Missile Launcher and Dimension Missile are researched; OpenApoc needs only the launcher topic
    for both.
14. **Dimension Shifter manufacturing** is out of reach in OpenApoc, because its research is hidden
    (item 10). The other 41 products match the original in man-hours, cost, workshop size and
    research needed.
15. **Research in the alien dimension.** The original skips the hourly work, research included,
    while the alien dimension is the current city; OpenApoc keeps researching. (Not checked in
    play.)

## Open questions

- What the second alien count in the base record (+0x25A) holds, and why research takes from it
  first.
- The exact condition of the Alien Dimension opening in `0x3AC90`.
- The last check of `0xAB6D0` (which scientists can work).
- The per-item flag cleared on completion, and the Ufopaedia entries each topic opens.
