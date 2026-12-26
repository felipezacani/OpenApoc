# Brainsucker attack: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`,
  Ghidra program `TACP_GOG`), 2026-12-26. Addresses are GOG addresses.
- Leads: doc/battle-rules-spec.md item 7 (unit +0x2E), doc/battle-ai-spec.md (fixed routine
  `0x8F3F0`), doc/battle-behaviour-spec.md (reaction "jump" `0xC14D0` / `0xBE9C0`),
  doc/brainsucker-pod-spec.md (hatching, same per-frame driver `0x6AF70`).
- Time: the battle advances by the game-speed value `0xE6C24` (0 paused, 1 slow, 2 normal, 4 fast)
  each frame; one original tick is 1/36 s at normal speed, 4 OpenApoc ticks. `random(n)` is
  inclusive (0..n).

Unit fields used (battle unit record, 0x49C bytes at `0x109ED0`):

| Field | Meaning |
|---|---|
| +0x2A | "Has been brainsucked" flag (set by a successful take-over, cleared only at unit creation) |
| +0x2B | Brainsucker only: attachment counter, 0 = not attached |
| +0x2C | Brainsucker only: index of its victim (-1 none) |
| +0x2D | Brainsucker only: its facing relative to the victim's (eighths) |
| +0x2E | Victim only: index of the brainsucker on it (-1 none) |
| +0x96 | Sex (0 male, 1 female, 2 none; chooses death and pain sounds) |
| +0x2BD | Airborne / flying flag (2 while a leap is in the air) |

## 1. Who can be a victim (`0x6BEE0`)

A unit can carry a brainsucker only if its unit kind is 0, 14..20, 22..24 or 27 (human and android
kinds; 21, the corporate boss, and 25, 26 are excluded) **and** its sex byte +0x96 is not 2. Every
alien kind is excluded. On top of that, every step below also requires the victim to be alive
(health > 0), conscious (stun below health), hostile to the brainsucker's side (`0x21B30`), not
already brainsucked (+0x2A = 0) and without a brainsucker on it (+0x2E = -1).

## 2. Getting next to a victim (AI, `0x8F3F0`)

The battle AI's fixed routine for brainsuckers (doc/battle-ai-spec.md) is skipped while the
brainsucker is attached (+0x2B set). Otherwise it picks the nearest unit of the nearest enemy group
that passes section 1 (alive, conscious, not brainsucked, no brainsucker on it, kind test) and
orders a run there in aggressive mode unless it is already within 1 tile in x and y on the same
level. The AI does not order the leap itself: the leap is automatic (section 3).

## 3. The leap (`0x6B910`)

### 3.1 When it is tried

- **Real time:** every frame with a non-zero game speed, `0x6AF70` calls `0x6B7E0`, which serves
  **one** brainsucker per frame, round robin over the brainsuckers that are alive and conscious (or
  that are down but still attached). For it, it tries a leap (`0x6B910`), then the end-of-attachment
  check (`0x6BCB0`, section 5). After that the attachment counters of **all** units are updated
  (`0x6BF30`, section 4). With n brainsuckers, each one gets a leap attempt every n frames.
- **Turn-based:** the same driver runs in the main frame loop, but the leap is refused unless the
  brainsucker's side and organisation are the ones whose turn it is; during the activity frames of a
  turn (`0xBCD00`) the driver runs without leap attempts. A brainsucker also leaps as its only
  turn-based **reaction** (section 6).

### 3.2 Target choice

Nothing happens while the brainsucker is airborne (+0x2BD set; this is also the case while it is
attached, section 4). Otherwise every unit record is scanned in record order and the **first** one
that passes all of these is taken (not the nearest):

1. section 1 (kind and sex, alive, conscious, hostile, not brainsucked, no brainsucker on it);
2. seen by the brainsucker's side (the victim's "seen by organisation" byte is non-zero);
3. on one of the 8 tiles around the brainsucker (x and y differences at most 1, not both 0);
4. not more than 2 levels **above** the brainsucker (any number of levels below is allowed);
5. a leap path exists (3.3);
6. in turn-based play, the brainsucker can pay **20% of its TUs for the turn** (80 quarter percent
   through `0xBADA0`, counting the reserve). Real time charges nothing. If the charge fails, the
   leap that 3.3 has just prepared is cancelled and the brainsucker stays where it is; the scan
   stops.

### 3.3 The flight (`0x81DC0`, `0x83630`)

The leap is a ballistic arc computed from the centre of the brainsucker's tile, just above its feet,
to the centre of the victim's tile at the **top of the victim's head** (the victim's height in its
current stance above its feet). For a victim straight north, south, east or west whose stance
height is 30..40, the arc is computed against height 29 instead. The arc is traced against terrain
and units; if it is blocked, or the map's table of 148 moving objects is full, there is no leap and
the next unit is tried. On success the brainsucker becomes a moving object (kind 5) and is marked
airborne (+0x2BD = 2). If the victim is walking, the leap's horizontal speed gets a lead along the
victim's movement (proportional to the victim's speed towards its next tile). The jump animation
starts (20 ticks of the animation timer).

While it flies, the brainsucker moves with the object. When the arc meets a unit (`0x84C30` returns
"hit a unit") the object stops dead and the take-hold test (3.4) runs. If the test fails, the
brainsucker just drops straight down from that point and lands; landing a brainsucker never costs
it fall damage (doc/battle-rules-spec.md 8). Nothing stuns or hurts it for missing.

### 3.4 Taking hold (`0x84890`)

The unit struck must pass section 1 again (alive, conscious, hostile, not brainsucked, no
brainsucker on it, kind and sex); it need not be the unit aimed at. The brainsucker must itself be
alive and conscious. Then the body part struck is worked out from the impact point (`0x631E0`, the
same routine as for shots):

- a **standing** victim: only the **head** counts (impact above 4/5 of its standing height);
- a **kneeling** victim: any part but the legs (impact at 2/5 of its kneeling height or higher);
- a **prone** victim: any part but the legs (prone, the legs are the part struck from the quarter
  behind it).

On success: the brainsucker's counter +0x2B = **36**, victim +0x2C, relative facing
+0x2D = (own facing - victim's facing) mod 8; the victim's +0x2E = the brainsucker. The flight object
is removed, but the brainsucker stays marked airborne. Sighting is updated (the victim sees it), the
attack sounds are queued over the attachment time (sucking sounds and the victim's pain sounds), and
in turn-based play units get a reaction chance against the brainsucker (`0xBCDC0`, actor = the
brainsucker, no target).

## 4. While attached (`0x6BF30`, every frame)

For every brainsucker whose counter is above 1 and whose victim still has it (+0x2E set):

- **Counter:** goes down by half the game speed per frame: every other frame at speed 1, 1 a frame
  at speed 2, 2 a frame at speed 4 (stopping at 1). It goes from 36 to 1 in 35 steps of 2 ticks:
  **70 ticks, about 1.94 s of game time** at any speed (the sounds are timed on 56 ms per count,
  2.0 s). Nothing in it is random.
- **Position:** the brainsucker is put at the victim's position, on top of its head (the victim's
  z plus its stance height), facing the victim's facing plus +0x2D. It follows the victim wherever
  it goes.
- Both sides see each other (seen bytes set to 36 ticks).
- The sucking animation plays (frames of 4 and 3 ticks alternately).

The victim keeps acting. Nothing freezes it in real time; what changes is:

- its aiming error gets a term of 1000 (doc/battle-rules-spec.md item 7) and its throwing error one
  of 1000 (item 4 of the throw rule): it practically cannot hit anything;
- aliens do not pick it as an automatic target (`0x67B60`);
- it cannot leave the map (`0x22670`);
- no other brainsucker can take it, and the AI's psionic target filter (`0x93420`) skips it.

In turn-based play the activity check (`0xBCC40`) treats a living, attached brainsucker as activity
still going on, so the whole attachment plays out before anyone can act again: in turn-based play
the victim does not get to act while the brainsucker is on it.

There is **no** rule that sends a shot at the victim's head to the brainsucker. Shots test units by
their positions and sizes (`0x5CDD0`), and the brainsucker is a unit of its own sitting above the
victim's head, so it can be hit (and the victim can be hit instead) by the normal rules. No medikit
or healing rule reads +0x2E or +0x2B, and stunning the victim does not end the attachment.

## 5. Coming off (`0x6BCB0`)

Run for the served brainsucker each frame (section 3.1) and, in turn-based play, after a reaction
shot for every attached brainsucker that is dead or out (`0xBDC30`), and in the reaction jump loop
(section 6). It acts when the brainsucker is attached and one of these holds:

1. the counter has reached 1 (the end of the 70 ticks), or
2. the victim has no health left (dead), or
3. the brainsucker has no health left, or is stunned (stun at least its health), or
4. the victim no longer holds it (+0x2E = -1; the teleporter clears it when the victim teleports
   to another tile, `0xAA180`).

It also needs a free slot in the 148-entry moving-object table, else it waits for a later frame.
The brainsucker becomes a falling object at its current position, moving horizontally with the
victim's movement, and drops to the ground (no fall damage).

- **Cases 2..4 (pulled off early):** the link is cleared on both sides. The brainsucker survives
  (unless it was already dead) and can leap again after landing. The victim is untouched.
- **Case 1 (the full 70 ticks):** the take-over roll (`0x6C090`).

### 5.1 The take-over roll (`0x6C090`)

- Helmet protection P: for a victim whose body kind wears armour items (+0x45 = 0) and has an item
  in the head slot, P = half the armour value of that helmet's armour type (the type's rating, not
  the worn item's current value), rounded down; otherwise 0.
- Roll `random(99)` (0..99): the victim is taken over when the roll is below **80 - P**. Chance
  (80 - P)%: 80% bare-headed, less with a helmet.

On success:

1. the victim is marked brainsucked (+0x2A = 1, for the rest of the battle);
2. score: the brainsucker's side's kill table entry against the victim's side gains 2V (V the
   victim's value +0x44), the victim's side's entries against the brainsucker's side and against
   itself lose V each, and the victim's side's casualty total gains V (doc/battle-end-spec.md 5);
   if the brainsucker holds a squad order with grading on, the victim's health is added to that
   order's "dealt" tally (doc/battle-ai-spec.md 6);
3. the death morale routine (`0xB1E50`, kind 1) is run with the **brainsucker** as the dead unit
   (as written; the brainsucker's death below runs it again, see open questions);
4. when the victim was the player's, the message "Unit Brainsucked: " + its name (TACP string
   24.35) is posted at its tile;
5. the victim changes control (`0x6C2C0`, the routine also used by mind control) to organisation 1
   (the aliens) on the brainsucker's side. This joins it to an alien squad (the nearest one with
   1..5 members, else an empty one; if the aliens' six squads are all full the change is refused and
   the victim stays on its side, although +0x2A is already set), clears its orders, ends a low morale
   state, raises morale to at least 40, sets its behaviour settings to the computer's defaults
   (cautious, the usual fire mode, standing), **halves its current TUs**, and runs the end-of-battle
   check (doc/battle-end-spec.md, doc/morale-spec.md 6). No stat is changed: nothing raises its
   psionic defence.

**Always, success or not:** the brainsucker's link is cleared and it **dies** (`0x60080`, no killer
credited); the victim's +0x2E is cleared. A failed roll leaves the victim on its side, unharmed,
and the brainsucker dead.

## 6. Turn-based reaction

When a unit acts in turn-based play (doc/battle-behaviour-spec.md 1), a brainsucker that wins the
reaction test has one possible reaction, the jump (`0xC14D0`): only when the actor passes the kind
and sex test, is not brainsucked, stands on one of the 8 tiles around it and is not more than 2
levels above. During the reaction the current turn is switched to the brainsucker's side
(`0xBDB20`), so the leap rules of section 3 apply in full, including the 20% TU charge; the leap
picks its own target by section 3.2 (the first valid unit in record order, which may be another
adjacent unit than the actor). The reaction loop (`0xBE9C0`) runs frames until the brainsucker is no
longer airborne, i.e. through the flight, the whole attachment and the fall.

## 7. Comparison with OpenApoc

Compared with the fork's working tree on 2026-12-26 (including the uncommitted checks in
`UnitAIDefault::think` and `BattleUnit::useBrainsucker` that skip unconscious victims and victims
that already carry one, and the `BattleUnit::updateAI` early return while brainsucking).

1. **Take-over chance.** Original: `random(99)` below 80 - helmet armour / 2, so 80% bare-headed and
   less with a helmet. OpenApoc: a flat 66% (`BRAINSUCK_CHANCE`), no helmet term.
2. **Duration.** Original: 70 ticks (about 1.94 s) from taking hold, then the next round-robin visit
   (one brainsucker per frame). OpenApoc: 2 s (`TICKS_TO_BRAINSUCK`) and, in addition, waits until no
   interrupt is pending (`interruptQueue` and `interruptUnits` empty).
3. **Psionic defence.** OpenApoc sets the victim's psi defence to 100 after the take-over; the
   original changes no stat.
4. **Victims.** Original: kinds 0, 14..20, 22..24, 27 with sex byte not 2 (`0x6BEE0`), hostile,
   seen, not already brainsucked (+0x2A). OpenApoc: any visible enemy whose damage modifier lets
   Brainsucker damage through (`dealDamage(100, ...) != 0`), plus `immuneToBrainsuckers` in the
   original-AI port. Which agent types the two tests let through was not compared one by one. OpenApoc
   has no lasting "was brainsucked" mark, so a unit taken over and later recovered (mind control)
   can be taken again.
5. **Target choice for the leap.** Original: the first valid unit in record order on the 8
   neighbouring tiles. OpenApoc's `useBrainsucker` tries tiles in an order built from the facing
   (straight ahead first); `UnitAIDefault` picks the first adjacent visible enemy.
6. **Levels.** Original: the victim may be up to 2 levels above and any number below. OpenApoc: at
   most 1 level up or down (AI test `|dz| <= 1`, `useBrainsucker` tries z - 1..z + 1).
7. **Leap path.** Original: the leap needs a free ballistic arc (`0x81DC0`), aimed at the top of the
   head, with a lead for a walking victim. OpenApoc: `BattleUnitTileHelper::canEnterTile` on the
   target tile and a jump to the victim's eye position plus 0.8 s of its velocity, then
   `canLaunch`.
8. **TU cost.** Original: 20% of the turn's TUs for the leap in turn-based play, nothing on taking
   hold. OpenApoc: the leap is free; taking hold spends all remaining TUs (`spendRemainingTU`).
9. **Taking hold.** Original: a standing victim must be struck in the head (top fifth); kneeling or
   prone, anywhere but the legs. OpenApoc: the brainsucker must be descending (or near the top of
   the arc, `velocity.z < 0.1`) and below the victim's eye height.
10. **Missing.** Original: a brainsucker that strikes a unit it cannot take just drops to the ground,
    unharmed. OpenApoc stuns it (`applyDamageDirect` with stun of health + a turn's ticks) when it
    falls onto a unit that already has a brainsucker or is immune.
11. **Victim knocked out.** Original: stunning the victim does not end the attachment (only its
    death does); the take-over still happens. OpenApoc cancels the attachment when the victim is not
    conscious (`BattleUnitMission::update`, Brainsuck case) and the brainsucker falls off alive.
12. **Shots at the head.** Original: no redirection; the brainsucker sitting on the head is hit by the
    normal position test. OpenApoc sends every hit on the helmet to the brainsucker
    (`BattleUnit::handleCollision`) and lets a shot pass through the victim's head when a
    brainsucker is on it (line-of-fire helper).
13. **Where it sits.** Original: on top of the head (victim z + stance height). OpenApoc: at the
    victim's muzzle (eye) location.
14. **Turn-based play.** Original: while an attached brainsucker lives, the turn-based activity
    check holds everything until it comes off, so the victim cannot act; the reaction is always the
    leap. OpenApoc spends the brainsucker's remaining TUs and runs the 2 s in game ticks; whether the
    victim can act meanwhile was not traced. OpenApoc's interrupts run the unit AI
    (`aiList.think(..., true)`), where the default AI's autoattack can produce the leap.
15. **Pulled off by teleporting.** Original: a victim teleporting to another tile loses the
    brainsucker, which falls where it was. OpenApoc: the brainsucker keeps following
    (`advanceBrainsucker` puts it on the victim's muzzle each update); not handled as a detach.
16. **Score and messages.** Original: kill table +2V / -V / -V, casualties +V, the death morale of the
    brainsucker, "Unit Brainsucked: name". OpenApoc: `casualtyPenalty -= value` for the player's unit
    and the `AgentBrainsucked` event; the brainsucker's `die` gives the usual death effects. The kill
    table entries were not matched in detail.
17. **Squads full.** Original: if the aliens have no squad room, the victim is not taken over (but is
    marked). OpenApoc's `changeOwner` always succeeds.
18. **Scheduling.** Original: one brainsucker per frame gets a leap attempt (round robin). OpenApoc:
    each brainsucker's AI decides on its own schedule.

Same in both: the brainsucker always dies at the end of a full attachment, success or failure; the
victim changes to the aliens' side with low morale ended, morale at least 40 and TUs halved; it
comes off alive when it is killed or stunned (OpenApoc: `cancelMissions(state, true)` on going down)
or the victim dies; the firer and thrower penalties (OpenApoc: `AEquipment` dispersion 10); aliens
do not auto-target a victim; a victim cannot carry two.

## 8. Open questions

1. The 50 and 0 passed to the arc routine `0x81DC0` (50 is squared and used in the path trace, maybe
   a clearance radius; 0 is a flag about units on the target tile) were not decoded, nor the arc's
   speed and gravity constants (10000, 256, 0.242). The flight time of a leap is therefore not given.
2. Whether +0x2BD stays 2 for the whole attachment was inferred (no code clears it on taking hold,
   and the turn-based reaction loop waits on it), not watched in a running game.
3. The death morale routine `0xB1E50` is called with the brainsucker's index on a successful take-over,
   and again by the brainsucker's death `0x60080`. Whether this double call (and the use of the
   brainsucker rather than the victim) is what the game really does in play was not checked; it reads
   like a slip in the original.
4. Unit kinds 25 and 26 are not named; sex byte 2 is assumed to be the androids (the byte selects the
   male/female death sounds), not confirmed against the agent data.
5. The helmet armour values were not read from the original's armour records. With OpenApoc's
   extracted values (Megapol helmet 44, Marsec head unit 38, X-COM head shield 75) the chances are
   58%, 61% and 43%, against 80% bare-headed; that the extracted value is the same rating the
   original reads is assumed.
6. Exactly which unit a shot at the victim's head strikes first (the victim or the brainsucker above
   it) depends on the projectile's unit test order (`0x5CDD0`), not traced.
7. In real time the victim's own AI and orders are not stopped by the attachment as far as the
   readers of +0x2E show; nothing else that would freeze it was found, but movement code was not
   read line by line.

## 9. Status in the fork (2026-12-26)

Done, following the original:

- An attached brainsucker takes no new orders (`BattleUnit::updateAI`), and the AI and
  `useBrainsucker` skip victims that are not conscious or already carry one. Before, the AI sent
  the brainsucker (and the others) at the same victim again and again, and each new order pulled
  it off before the take-over; most attacks never finished.
- Item 1: the chance is 80 less half the helmet's armour value (`BRAINSUCK_CHANCE`).
- Item 2: the attachment lasts the original's 70 ticks (`TICKS_TO_BRAINSUCK`); OpenApoc's wait for
  pending interrupts is kept.
- Item 3: the victim's psionic defence is no longer set to 100.
- Item 11: a knocked-out victim keeps the brainsucker; only its death pulls it off.
- The ground arena deploys walking units (`spawn_walking_units`), so sides of brainsuckers or
  walking aliens alone take part.

Done in a second pass (2026-12-26):

- Item 4: `BattleUnit::canBeBrainsuckedBy` is the one victim test (AI, leap, taking hold): a host
  type, alive, conscious, hostile to the brainsucker, never taken before (`BattleUnit::brainsucked`,
  saved) and without one on it. The host types come from the original's battle id (the agent
  type record's last field): the extractor sets `AgentType::immuneToBrainsuckers` for every type
  but ids 0, 14..20, 22..24 and 27, which leaves X-COM humans and hybrids, the scientists, police,
  police chief, cultists, cult leader, politician, corporate hoods, gangsters, gang leader and
  building security; the common patch makes the X-COM androids and OpenApoc's base turrets immune.
  The flag was never saved before (missing from `gamestate_serialize.xml`), so the patch's
  android immunity had no effect; saves without it get the flags from the game data on loading.
  Before, any unit Brainsucker damage could hurt was a victim, civilians included.
- Item 5: the leap takes the first unit in unit order that qualifies, not the tile ahead first.
- Item 6: the victim may be up to 2 levels above and any number below (`useBrainsucker`, the AI's
  autoattack, `BattleUnit::canLaunch` for brainsuckers).
- Item 8: in turn-based play the leap costs 20% of the turn's time units; taking hold is free (it
  used to spend all of them).
- Item 9: a standing victim is taken only on the head (above 4/5 of its height), a kneeling one
  from 2/5 of its height up, a prone one anywhere.
- Item 15: a victim that teleports leaves the brainsucker behind, falling.
- Item 16: a take-over moves the player's combat rating by twice the victim's value (up when the
  brainsucker is the player's, down when the victim is) and counts the victim as a casualty.
- Item 17: `BattleUnit::changeOwner` refuses the change when the new side has no room in its six
  squads; the victim keeps the "taken over" mark anyway. Mind control goes through the same
  change, as in the original.
- Leaps also need the brainsucker's side to see the victim (section 3.2, 2); before, any unit on
  the next tiles would do.
- Test: tests/test_og_brainsucker.cpp (host types, sight, the mark, the turn-based cost, full
  squads).

Kept, with the reason:

- Item 7: OpenApoc's leap is its own jump physics; the path test is a straight line from the
  brainsucker to the victim's head through scenery, not the original's traced arc.
- Item 10: a miss still stuns the brainsucker: it is how OpenApoc gets it off a unit it landed on.
- Items 12 and 13: the brainsucker sits at the victim's eye level and hits on the helmet go to it.
  Putting it on top of the head would change how the two units' shapes overlap on screen and in
  the line-of-fire tests, which needs checking by eye in play.
- Item 14: turn-based play does not hold everything while a brainsucker is attached; the victim's
  side can still act during the 1.94 seconds.
- Item 18: OpenApoc's unit AIs decide on their own schedules rather than one brainsucker per frame.
  With several brainsuckers this makes leaps come sooner than in the original.
