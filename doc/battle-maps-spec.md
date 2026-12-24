# Battle maps: behaviour of the original game

Reverse-engineered behaviour notes on how the original picks and builds a battle map, written
from analysis of the original executables. They contain no original code, decompiler output or
disassembly; the raw analysis stays in the private reverse-engineering workspace.

## Source

- Analysed in the patched GOG build (`UFO2P.EXE` and `TACP.EXE`, the reference build),
  2026-12-24. Addresses are GOG virtual addresses of the ELF conversions.
- Started from the audit in [vanilla-audit/maps-agents-ufopaedia.md](vanilla-audit/maps-agents-ufopaedia.md)
  (M1-M7); every rule below was read again in the original.

## 1. Building function to battle map (confidence: high)

- The city program keeps one 16-bit map number per building function (table `0xDF8A2`,
  indexed by the function number, 1-based map numbers). The map files are named by that number
  (`32POWER` is map 32).
- Most functions use their own map. The functions with no map of their own use another one:

| Function | Map used |
|---|---|
| 9 Sensodrome | 50 `50SENSO` |
| 13 Car Park | 12 `12SHOPS` |
| 16 Hotel | 15 `15ACPOSH` |
| 17 Atmosphere Processor | 18 `18HYDRO` |
| 24 Car Factory | 25 `25FLYER` |
| 29 Ruins | 28 `28SLUMS` |
| 31 Space Ship | 8 `08PORT` |
| 34 Outdoor Parks | 11 `11PARK` |

- Function 32, Power Station, uses its own map, `32POWER`.
- No city of the five has a building with function 13, 16, 17, 29, 31 or 34 (counted in the
  extracted buildings of all five difficulty maps), so of these only the Car Factory and the
  Sensodrome substitutions matter in play.

**OpenApoc.** The extractor (`tools/extractors/extract_buildings.cpp`) uses the function number
minus one as the index into its list of map names, with substitutions for the functions without
a map. The substitution meant for function 31 (index 30) was written for index 31, which is the
Power Station, so every Power Station was fought on the Space Port map. Fixed: the substitution is
now on index 30. The substitutions for functions 13, 17 and 29 differ from the original's
(`11PARK`, `20WATER`, `11PARK`), but no city building has those functions, so they are left as
they are.
