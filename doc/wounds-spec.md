# Fatal wounds, bleeding and the medikit: behaviour of the original game

Reverse-engineered behaviour notes, written from analysis of the original executables. They contain
no original code, decompiler output or disassembly; the raw analysis artifacts stay in the private
reverse-engineering workspace and must not be copied into OpenApoc.

## Source

- Analysed in the patched GOG build (`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`),
  2026-12-24. Addresses are GOG addresses.
- Leads from [vanilla-audit/battle-effects.md](vanilla-audit/battle-effects.md) sections 2.10 and
  2.11, re-read in the program.
- One original tick is 1/36 s, 4 OpenApoc ticks.

## 1. Bleeding (`0x22210`)

Every 100 original ticks (400 OpenApoc ticks), each unit that still has health, conscious or not,
loses health equal to the sum of its fatal wounds over all body parts. At 0 health it dies through
the normal death routine (`0x60080`), so the death changes morale as any other death does
([morale-spec.md](morale-spec.md) section 2.2). Bleeding itself does not cost morale.

Turn-based play: between rounds the original simulates 400 of its ticks (`0xB6E50`), so bleeding
happens 4 times per round.

## 2. The medikit in real time (`0xA37A0`, every tick)

Each unit has two healing slots, one for each hand, each holding a body part and a timer. Every
tick, for a unit that is alive and conscious:

1. A slot is cleared when its body part has no wound left, when its hand no longer holds a medikit,
   or (the second slot only) when both slots name the same body part.
2. While the unit moves, fires or throws, the timers of its slots are set back to 150 original
   ticks (600 OpenApoc ticks).
3. Otherwise each timer counts down by the game speed. When it runs out, the body part loses one
   wound and the unit gains 5 health (up to its maximum). If the part is still wounded, the timer
   starts again at 150; otherwise the slot is cleared.

Choosing a body part on a hand's medikit screen (command handler around `0x3FFD5`) puts that part
in that hand's slot with a full timer, unless the other hand's slot is already healing that part.
So two medikits heal two body parts at once, each at one wound per 150 ticks (about 4 s).

## 3. The medikit in turn-based play

Choosing a body part costs time units through the normal spending routine (`0xBADA0`) and removes
one wound at once. It gives no health. The cost is 150 / 400 of the unit's maximum time units, at
least 1; the "not enough time units" message shows that figure. The real-time slots do nothing in
turn-based play.

## 4. Wounds from hits

A hit over max health / 8 may wound the part hit, but only a part with no wound yet, and a hit that
brings the unit down gives none; on the legs of a humanoid the wound is not given when it would
take the movement speed below 1. So hits give each part at most one wound. Detail in
[aim-and-cap-spec.md](aim-and-cap-spec.md) D.

## 5. Comparison with OpenApoc

Fixed in the fork:

- **Bleeding** (section 1): OpenApoc bled every 576 OpenApoc ticks (144 original ticks) and once
  per turn in turn-based play.
- **Medikit** (sections 2 and 3): OpenApoc had one healing part for both hands, healed every 576
  ticks with +6 health (5 plus the tick's bleeding), was not slowed by moving, and gave +5 health
  in turn-based play.

Same in both: the turn-based cost (37.5% of the unit's time units at the start of its turn).
- **Wounds from hits** (section 4, fixed 2026-12-25): every hit over max health / 8 could add a
  wound, to a part already wounded or on a killing hit too.
