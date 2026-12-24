# Bases: behaviour of the original game

What the original does with bases: facilities, stores, alien containment, manufacturing, buying a
base and the first base. Written from reading the original's final (GOG) city program
`UFO2P_GOG`; addresses are virtual addresses in that program. Strings are written `G.N`, group G,
index N of the original's string getter.

Related specs: wages, repair, healing and training in
[screens-and-periodic-steps-spec.md](screens-and-periodic-steps-spec.md); research and the
manufacturing topics in [research-spec.md](research-spec.md); base defence and the loss of a base
in [game-sequence-spec.md](game-sequence-spec.md) and
[organisations-spec.md](organisations-spec.md). The audit this spec settles is
[vanilla-audit/bases.md](vanilla-audit/bases.md).

## 1. Alien containment

**Space per specimen.** The original keeps one space value per species in a 15-entry byte table
(`0xDEF0D`; file offset `0x1405B1` in the CD's v1.0 `UFO2P.EXE`, same values in GOG). The table is
indexed by the original's alien order (Multiworm Egg, Brainsucker, Multiworm, Hyperworm,
Chrysalis, Anthropod, Skeletoid, Spitter, Popper, Megaspawn, Psimorph, Queenspawn, Micronoid,
Brainsucker Pod, Overspawn) and gives 2 1 5 1 2 1 1 1 1 12 12 20 1 1 20. A live and a dead
specimen of a species take the same space, with one exception: every reader of the table (stores
count `0x5F290`, and the arrival, screen and battle routines that read it) gives the **dead
Multiworm 1** instead of its table value 5.

So a live Psimorph takes 12 (OpenApoc had 5) and a dead Multiworm 1 (OpenApoc had 5). The
extractor now reads the table (`tools/extractors/extract_agent_types.cpp`) and applies the dead
Multiworm exception. The Overspawn, which OpenApoc adds in `common_patch`, already takes 20.

## 2. Facilities

**The base grid.** Each base keeps an 8x8 grid of tile types. A facility's type is written on its
top-left tile; the other three tiles of a size-2 facility hold markers that point back to it. So
a count of tiles of a facility type is a count of facilities, built or still under construction.

**Lab and workshop cap.** When the player picks a facility to build (`0x690F0`), the original
first checks that its cost is *less than* the balance (otherwise "Funds exceeded", 37.360 and
37.361). Then, for a lab or workshop, it counts the base's labs and workshops of the same size:

- small ones (Biochemistry Lab, Quantum Physics Lab, Workshop, types 26, 28, 32) together;
- large ones (the Advanced versions, types 27, 29, 33) together.

A small one is refused when the base already has 6 small ones, a large one when it has 4 large
ones, with "Building Regulations" (37.358) and "Regulation 44(1)(e) of the health and safety at
work (labs and workshops) act (2074) prohibits the construction of more than 6 small or more
than 4 large labs or workshops in any one basement. ..." (37.359). Other facilities are not
capped. The Advanced types are never in the build list, so in play only the small cap matters.
The starting base is placed without this check.

OpenApoc: `Base::canBuildFacility` returns `TooManyLabs` for a paid build over the cap, and the
base screen shows the original's title and text.

**Funds.** A balance equal to the cost is not enough: the cost must be less than the balance.
OpenApoc allowed an equal balance; it now refuses it as the original does.
