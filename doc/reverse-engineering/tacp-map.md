# TACP.EXE (battle program) map, CD v1.0

Addresses are virtual addresses in the ELF made by `tools/le2elf.py` (code at 0x10000, data at
0xE0000). Only what the combat experience work established; see
[`../combat-experience-spec.md`](../combat-experience-spec.md).

## Records

| Address | Stride x count | What |
|---|---|---|
| `0x109ED0` | 0x49C x 60 | Battle units |

The stat field offsets inside a battle unit were used during the combat experience work but not
written down. Recover them with `RangeXrefs` over one unit record (`0x109ED0`, length `0x49C`) and the
writers in `0xB3F74`.

## Functions

| Address | What it does |
|---|---|
| `0xB3F74` | Apply combat experience to each unit's stats at mission end |
| `0x15494` | Write per-unit results to `scenario/unitr.dat` |
| `0x10A37`, `0x10A92` | Calls of the two above in the end-of-mission sequence |

## Hand-over to the city program

The battle program writes `scenario/unitr.dat`; the city program reads it (UFO2P `0xB1DC0`) and
copies the finished stat values into its agent records (UFO2P `0xB21A8`). The string at TACP
`0xE0CFC` and UFO2P `0xD4170` is that file name.

## Patched (GOG) build

`TACP.EXE` SHA-1 `48ef00969d8880a0a152de1b652853fa7ac27393`. Data object at the same address
(0xE0000); code recompiled and moved. `0xB3F74` is at `0xB2510`, `0x15494` at `0x156A0`; both have
the same logic as in v1.0.
