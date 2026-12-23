# Reverse engineering the original game

How this project studies the original X-COM: Apocalypse executables to write behaviour specs, written
so a person or an agent can pick the work up cold. The specs themselves are in [`../`](../README.md).

## Rules (read first)

- The reverse engineering happens in a **private workspace outside this repository**
  (`/Volumes/DATA/Projects/OpenApoc-re` on the original machine's external drive, and
  `~/ProjectsLocal/OpenApoc-re` next to the local clone, rebuilt from these steps on 2026-12-04).
  Game executables, ELF conversions, the Ghidra project, decompiler output and disassembly dumps
  live there and **must never be committed here**, not even as snippets in an issue, commit
  message or comment.
- What crosses into this repository: behaviour descriptions in our own words, constants, tables of
  numbers, timings, formulas, field offsets and function/data addresses used as references (the
  `*-spec.md` files and the maps in this directory), and our own tools (`tools/`).
- OpenApoc code is changed only from the specs, never by looking at decompiled code.
- Upstream OpenApoc's maintainers ask for this (`DEVELOPMENT.md`, "Clean room and copyright rules").
  ReverseApoc (`github.com/ayrtondenner/ReverseApoc`, a byte-matching decompilation of the patched
  build) follows the same split: only its `specs/` folder may reach OpenApoc, and whoever implements
  must not read its `src/`. Do not read ReverseApoc's `src/` while working on OpenApoc code.

## What is being analysed

| Program | File on the CD | What it is |
|---|---|---|
| City / strategy game | `XCOM3/UFOEXE/UFO2P.EXE` | Cityscape, bases, organisations, UFOs, aliens in buildings |
| Battle | `XCOM3/TACEXE/TACP.EXE` | Tactical combat |

- Two builds:
  - **CD v1.0**, "XCOM APOC V1.00 25 June 1997": `UFO2P.EXE` SHA-1
    `6be861d611548f5a00b0b3bc49a82ed29d25fd4a`, `TACP.EXE` SHA-1
    `af32ccc371c153c514fb8e3cc80e765de380aef9`. Every address in these docs is for this build
    unless marked GOG.
  - **Patched GOG build**, the programs the GOG release actually runs: `UFO2P.EXE` SHA-1
    `e7488bf3de2efeaa3c1c72d3763eeeb35f727c56`, `TACP.EXE` SHA-1
    `48ef00969d8880a0a152de1b652853fa7ac27393`. They are installed in the game folder
    (`UFOEXE/`, `TACEXE/`; on the original machine `~/Games/X-COM Apocalypse`, from the GOG installer
    `setup_x-com_apocalypse_1.00_(28046).exe`). The GOG CD image (`CD/XCOM.BIN`, raw 2352-byte
    sectors) still contains the v1.0 programs, but newer art such as `UFODATA/TITLES.PCX`; the CD
    image OpenApoc uses on the original machine (`data/cd.iso`) has the old art, which is why
    OpenApoc's `test_images` fails there.
  - **Pre-release "Second Beta"** (programs dated 12 and 16 June 1997), from a third-party DOSBox
    repack ("XCom Apocalypse BETA - FilmBoy84 Version", game folder `XCOMA/`): `UFO2P.EXE` SHA-1
    `735a3ad8b638907632603ed173f167467755dedc`, `TACP.EXE` SHA-1
    `05cc388a273cd73aa521dd05988a743c7dfb81de`. In the workspace as `bin/*_BETA.EXE`,
    `elf/*_BETA.elf` and Ghidra programs `TACP_BETA` / `UFO2P_BETA`. Different data layout (TACP
    data object at 0xD0000), so compare it with recipe 11. Its battle AI is compared in
    [`../battle-ai-beta-comparison.md`](../battle-ai-beta-comparison.md).
- The "patched GOG build" is not a later patch: its two programs are byte-identical to
  `XCOM3/TACEXE/TACP4.EXE` and `XCOM3/UFOEXE/UFO2P4.EXE`, which the v1.0 CD carries next to
  `TACP.EXE` and `UFO2P.EXE`. How the CD's installer picks between them was not found (its
  `GSETUP.EXE` and the launcher name only `tacp.exe` / `ufo2p.exe`).
- The GOG build is a recompile of the same game: same object layout, data object identical apart
  from pointers into the code, code moved and encoded differently. Every routine the specs rely on
  was compared on 2026-12-02 and has the same logic (recipe 10); GOG addresses are listed at the
  end of `ufo2p-map.md` and `tacp-map.md`. Always say which build a finding comes from, and check
  new findings against the GOG build, which is what players run.
- Both are Watcom C programs bound to the DOS/4GW extender: a DOS MZ stub followed by an LE
  ("linear executable") image with a code object and a data object.
- OpenApoc's data extractor (`tools/extractors/`) already reads many tables straight out of these
  files, by **file offset**. Those offsets are the best starting points (see "Recipes").

## Setting up the workspace from scratch

Needs: macOS or Linux, Python 3, Java 21 (Temurin 21 was used), `bsdtar`, the user's CD image at
`OpenApoc/data/cd.iso`, and about 1.5 GB of disk. The GOG install's `CD/XCOM.BIN` also works
as the CD image once converted from raw 2352-byte sectors to 2048-byte ones (keep bytes 16-2063 of
each sector); it holds the v1.0 programs.

```sh
RE=/Volumes/DATA/Projects/OpenApoc-re          # any directory outside the OpenApoc repo
mkdir -p $RE/{downloads,tools,bin,elf,notes/decomp,ghidra-projects,gamedata}
cp -R doc/reverse-engineering/tools/* $RE/tools/   # run from the OpenApoc repo root
chmod +x $RE/tools/*.sh $RE/tools/*.py
cd $RE

# Ghidra 12.0.4 (official release, check the SHA-256 from its release notes)
curl -sSL -o downloads/ghidra_12.0.4.zip \
  https://github.com/NationalSecurityAgency/ghidra/releases/download/Ghidra_12.0.4_build/ghidra_12.0.4_PUBLIC_20260303.zip
echo "c3b458661d69e26e203d739c0c82d143cc8a4a29d9e571f099c2cf4bda62a120  downloads/ghidra_12.0.4.zip" | shasum -a 256 -c -
unzip -q downloads/ghidra_12.0.4.zip -d tools

# The two executables from the CD image, then check their SHA-1s against the table above
bsdtar -xf /path/to/OpenApoc/data/cd.iso -C bin --strip-components 2 \
  XCOM3/TACEXE/TACP.EXE XCOM3/UFOEXE/UFO2P.EXE
chmod u+r bin/*.EXE && shasum bin/*.EXE

# The patched GOG programs, from the GOG install (the program DOSBox runs), as *_GOG.EXE
cp "/path/to/X-COM Apocalypse/UFOEXE/UFO2P.EXE" bin/UFO2P_GOG.EXE
cp "/path/to/X-COM Apocalypse/TACEXE/TACP.EXE" bin/TACP_GOG.EXE
chmod u+rw bin/*_GOG.EXE && shasum bin/*_GOG.EXE

# Convert LE -> flat ELF (prints the objects and "unhandled: 0" when all relocations applied)
python3 -I tools/le2elf.py bin/TACP.EXE elf/TACP.elf
python3 -I tools/le2elf.py bin/UFO2P.EXE elf/UFO2P.elf
python3 -I tools/le2elf.py bin/TACP_GOG.EXE elf/TACP_GOG.elf
python3 -I tools/le2elf.py bin/UFO2P_GOG.EXE elf/UFO2P_GOG.elf

# Import and auto-analyse both into one Ghidra project (about 20 s each)
tools/ghidra_12.0.4_PUBLIC/support/analyzeHeadless ghidra-projects apoc \
  -import elf/TACP.elf elf/UFO2P.elf elf/TACP_GOG.elf elf/UFO2P_GOG.elf -overwrite \
  > notes/headless-import-elf.log 2>&1
grep -E "Import succeeded|Analysis succeeded" notes/headless-import-elf.log
```

Notes on the setup:

- Why the ELF conversion: Ghidra has no built-in LE loader. The community LX/LE loader extension
  (oshogbo/ghidra-lx-loader) would not register in headless mode, so `tools/le2elf.py` converts the
  LE image into a flat 32-bit ELF instead: each LE object at its preferred base, all internal
  relocations applied, 16:32 selectors written as 0 (flat model). Ghidra loads that as plain x86.
- Resulting layout: code at 0x10000 in both programs; data at 0xD0000 (UFO2P) and 0xE0000 (TACP).
- Bound executables carry the DOS/4GW stub before the LE image, so LE page offsets are relative to
  the inner MZ header whose `e_lfanew` points at the LE header, not to the start of the file.
  `le2elf.py` handles this; getting it wrong gives garbage code at the entry point.
- Game data files used for checks (e.g. `UFODATA/CITYMAP1.BLD`) can be pulled from the ISO the same
  way into `gamedata/`. They are original game data: keep them in the workspace.
- Workspace README: write one in `$RE/README.md` saying which directories hold game-derived material.

## Tools (`tools/`)

All are ours and contain nothing from the game. Run them from the workspace root.

| Tool | Use |
|---|---|
| `le2elf.py IN.EXE OUT.elf` | LE executable -> flat ELF (see above). |
| `fileoff2va.py bin/UFO2P.EXE OFFSET...` | Map extractor file offsets to ELF addresses. `--va VA...` maps back. |
| `readva.py elf/UFO2P.elf VA COUNT FORMAT [STRIDE]` | Print data at an address as Python `struct` entries, e.g. `readva.py elf/UFO2P.elf 0xDEEFE 14 B` or `... 0xDC758 45 21h 42`. Reads past a segment's file data (BSS) come back as zero. |
| `decomp.sh UFO2P OUT ADDR...` | Decompile the functions containing each address into `OUT` (creates a function if none exists). |
| `ghidra.sh UFO2P SCRIPT.java OUT ARGS...` | Run one of the scripts below on the project, read-only. Use `UFO2P_GOG` / `TACP_GOG` for the patched build. |
| `compare_semantics.py notes/printsfull_A.txt notes/printsfull_B.txt ADDR...` | For each function of build A, find the matching function of build B and list the data addresses and constants that differ (recipe 10). |
| `match_builds.py notes/printsfull_A.txt DATA_A notes/printsfull_B.txt DATA_B [-o PAIRS] [-m DATAMAP] ADDR...` | Pair functions of two builds whose data sits at different addresses (e.g. the beta, `0xd0000`, against v1.0, `0xe0000`), derive the data-address map, and diff each ADDR of A with its twin, B's addresses translated (recipe 11). |
| `translate_decomp.py PAIRS DATAMAP IN.c` | Rewrite build B's decompiled C into build A's function and data addresses, so the two can be diffed (recipe 11). |
| `callgraph.py notes/calls.txt up\|down ADDR [DEPTH]` | Callers or callees of a function as a tree, from a `FindInsn.java` dump of `'^CALL 0x'` (make the dump once per build). |
| `brain_rebuild.py EXPER.DAT [BRAIN.DAT] [-o OUT]` | Rebuild a `BRAIN.DAT` model from an experience file as the original does (battle-ai-spec 3), and compare with a reference model net by net. |
| `brain_ranges.py EXPER.DAT` | Per-net input minimum and maximum in an experience file. |
| `ufo_tables.py elf/UFO2P.elf OPENAPOC/data/common_patch/gamestate` | Compare the UFO caps, weekly production, weekly categories and incursion waves with OpenApoc's XML; prints which XML incursion each wave matches. |
| `research_table.py bin/UFO2P.EXE` | Print the 99 research records with names: lab, item and topic slots with their rules, score, man-hours (research-spec.md). |

Ghidra scripts (`tools/ghidra_scripts/`), each writes its result to the OUT file:

| Script | Arguments | Output |
|---|---|---|
| `RangeXrefs.java` | `START LENGTH` | Every function referencing any byte in the range, with which offsets. Best for "who uses this table". |
| `InsnRefs.java` | `ADDR...` | Every instruction referencing each address (READ / WRITE / CALL / DATA), with its function. Best for "who calls this" and "who writes this global". |
| `FindInsn.java` | `REGEX` | Every instruction whose text matches a Java regex. Best for "who writes field +0xD5 of any record". |
| `Disasm.java` | `START END [START END...]` | The instructions in each range. Needed to read call arguments (see pitfalls). |
| `Decompile.java` | `ADDR...` | Used by `decomp.sh`. |
| `FunctionPrints.java` | `[full]` | Every function's entry and instruction count, with code addresses masked; with `full`, the instructions too (input to `compare_semantics.py`). |

Each headless run takes 5-10 s of start-up, so batch several addresses per call. Decompiler output
goes to `notes/decomp/`, other dumps to `notes/*.txt`; both stay in the workspace.

## Recipes

These are the moves that found everything in the specs so far.

1. **Start from a known table.** Take a file offset from OpenApoc's extractor (`grep -rn
   OFFSET_START tools/extractors/`), convert it with `fileoff2va.py`, run `RangeXrefs` on the
   table's address and size. The few functions that touch it are the ones that implement the rule.
   Example: the UFO deposit crew table led to the deposit routine, which showed where buildings keep
   their aliens.
2. **Find a table OpenApoc hard-codes.** Some OpenApoc tables were typed in by hand with no source
   (e.g. `buildingFunctionDetectionWeights` in `tools/extractors/extractors.cpp`). Search the ELF
   for the first 8 values packed as int32, int16 and bytes, map the file offset to an address (data
   object: VA = offset - 0xC0000 + 0xD0000 in UFO2P), then `RangeXrefs` it. That found the
   detection routine in one step. Tables that sit next to it are often related: the species
   detection weights were found the same way from OpenApoc's per-species values.
3. **Learn a record layout from one user, then find every writer.** Once you know a field (e.g. a
   building's alien counts at +0xD4..+0xE1), search for writes with `FindInsn`. Run all the
   addressing forms, because each misses the others:
   - `^(MOV|ADD|SUB|INC|DEC) byte ptr \[E[A-Z]{2} \+ 0x(d[4-9a-f]|e1)\],` (base + offset)
   - `... \[E[A-Z]{2} \+ E[A-Z]{2}\*0x1 \+ 0xd4\],` (indexed)
   - `(d)?word ptr` versions (wider writes covering several fields)
   - `^LEA E[A-Z]{2},\[E[A-Z]{2} \+ 0xd5\]` (pointer formed first, written later)
   - for globals: `\[0x000d4d6[0-9a-f]\]` (absolute, 8 hex digits)
   Then decompile each writer and discard the ones that use another record with the same offset.
4. **Read call arguments from the disassembly.** Watcom passes arguments in EAX, EDX, EBX, ECX, so the
   decompiler often shows `FUN_0005d1d8()` with no arguments. Find the call sites with `FindInsn
   '^CALL 0x0005d1d8'` and disassemble 0x10-0x20 bytes before each: `MOV EAX,0x64` before the RNG
   call means `random(100)`.
5. **Name a global through the save format.** OpenApoc's `tools/extractors/docs/hexa.txt` documents
   some save-file offsets. The save loader (`0xA4054`, opens with mode `"rb"`) reads the file as a
   sequence of `fread(address, 1, size, file)` calls, so walking its disassembly and adding up the
   sizes tells which global sits at each file offset. That is how "time before next UFO incursion"
   (save offset 176) became the global 0xD5068.
6. **Find the start of something by its initial value.** The new game sets known values (date
   2084-03-07 12:00 = year 0x824, month index 2, day 7, hour 12). Search for stores of those
   constants into the date globals, or read the globals' built-in values with `readva.py`. Only the
   `.data` part has built-in values; BSS is zero until code fills it.
7. **Check a hypothesis against the data before believing it.** Dump the table (`readva.py`) and
   work an example by hand. This caught that the first incursion is always the same wave, and that
   none of the city map files contain starting aliens.
8. **Compare with OpenApoc last**, after the behaviour is written down, and record each difference in
   `../README.md`.
9. **Write it down as you go.** Put every finding, conclusion and open question into the spec and
   `../README.md` before reporting it, including what was not analysed.
10. **Check a finding against the GOG build.** Fingerprint both builds
    (`ghidra.sh UFO2P FunctionPrints.java notes/printsfull_UFO2P.txt full`, same for `UFO2P_GOG`),
    then `compare_semantics.py notes/printsfull_UFO2P.txt notes/printsfull_UFO2P_GOG.txt ADDR...`.
    It pairs functions by the data they reference (identical addresses in both builds) and lists
    what differs. Ignore the encoding noise described under "Pitfalls"; anything else, diff the two
    functions' instructions by hand. Data tables can be compared directly: the data objects are
    byte-identical apart from code pointers.
11. **Compare a build with a different data layout** (the beta). Fingerprint it
    (`ghidra.sh TACP_BETA FunctionPrints.java notes/printsfull_TACP_BETA.txt full`), then
    `match_builds.py notes/printsfull_TACP.txt 0xe0000 notes/printsfull_TACP_BETA.txt 0xd0000 -o
    notes/beta_pairs_tacp.txt -m notes/beta_datamap_tacp.txt ADDR...`. It anchors on functions
    identical apart from data addresses (about 1000 of 1600), fills the gaps by similarity, maps
    the data addresses through the aligned instructions and prints a diff per function. Normalise
    the hex form of both sides before diffing (done in the tool) or every address shows up as a
    difference. For a readable comparison, decompile both functions (`decomp.sh`), run the beta
    file through `translate_decomp.py` with the pairs and map, and diff after renaming the
    decompiler's local variables (`iVarN`, `local_xx`), which differ between builds. Counting the
    constants each function uses in both builds is a quick check that no formula changed.
    Pitfalls: a function the matcher leaves unpaired may simply have a different entry (the beta's
    give-up check was paired by hand); functions outside the range you scan can differ too (the
    group moves sit past the AI block).

## Pitfalls

- **Decompiler output.** `extraout_EAX`/`extraout_ECX` are values left in registers by a call;
  `CONCAT22`/`CONCAT44` are register-pair noise. A dword read at A shifted right by 16 (`x >> 0x10`)
  usually means "the 16-bit field at A+2". Loop counters and argument lists are often wrong; trust
  the disassembly over the decompiled C when they disagree.
- **RNG.** The city RNG (`0x5D1D8`) returns `0..n` inclusive. `random(100) < 20` is a 20/101 chance.
- **Records found through a table's address vs a pointer.** Some code reaches records through a
  pointer register (`[ESI + 0x15c]`), other code through absolute addresses (`[EDX + 0x161134]`, which
  is the vehicle table base 0x160FD8 + 0x15C). Search both forms.
- **"Nothing writes X" needs every addressing form.** The claim that a new game seeds no aliens
  came from a search for writes like `[reg + 0xd5]`. The seeding routine (v1.0 `0x15400`) writes
  `[EDX + EAX*0x2 + 0xd5]`, which that search did not match, and the routine was later filed as
  "initial relations" without being read to the end. Search with a pattern that allows any base
  and index (`FindInsn.java` with `\[[^\]]*\+ 0xd5\]`), read every function a finding rests on to
  its last instruction, and treat a conflict with what players see in the game as a sign that the
  analysis is incomplete, not that the players are wrong.
- **Same offset, different record.** Offsets such as +0xD5 or +0x11 exist in many structures. Confirm
  the base (building table, vehicle table, organisation table) before trusting a hit.
- **File offsets vs addresses.** Extractor offsets are into the `.EXE` file; Ghidra addresses are ELF
  virtual addresses. Use `fileoff2va.py`.
  The extractor's offsets are for the **v1.0** files: map them with `fileoff2va.py bin/UFO2P.EXE`,
  never with the GOG executable, whose code object is a different size (the same offset lands in
  unrelated data). The resulting data address is valid for both builds.
- **macOS shell.** zsh does not split `$VAR` into words: use arrays or `${=VAR}`. Quote `--include`
  globs. `/usr/bin/c++` from the Command Line Tools fails to link on this machine (tapi "unknown
  architecture"); compile scratch C++ with the Xcode compiler and `-isysroot` from OpenApoc's
  `build/CMakeCache.txt` (`CMAKE_CXX_COMPILER`, `CMAKE_OSX_SYSROOT`).
- **Comparing builds.** The GOG build was recompiled, so the same logic is encoded differently:
  v1.0 often reads a 16-bit field at X as `MOV r,dword ptr [.. + X-2]` then `SAR r,0x10` where GOG
  uses `MOVSX r,word ptr [.. + X]` (a byte at X as dword at X-3 shifted by 0x18 likewise);
  multiplications become shift-and-add sequences (`IMUL r,r,0x2710` vs five shifts and adds); GOG
  pads with `NOP` and `LEA r,[r]`. `compare_semantics.py` rewrites the 16-bit idiom; the rest shows
  up as small count differences in constants such as 0x2, 0x3, 0x8, 0x18. Two functions with
  identical bodies (e.g. `0x705F8` and `0x5F15C`) both match the same GOG function; place them by
  their neighbours.
- **Ghidra exit codes.** The wrapper scripts end with `grep`, so "exit 1" can just mean nothing
  matched. Read the OUT file and `notes/ghidra-last.log`.

## Verifying an OpenApoc rewrite against the original logic

When replacing code (e.g. Boost's calendar), keep a copy of the old implementation, build a small
harness that prints every output for a large sample of inputs, run it with old and new code, and
`cmp` the outputs. The same works for behaviour rules: write the rule from the spec, then compare
against hand-worked examples from the tables.

## Backup and recovery

The workspace has no backup on the original machine (no Time Machine, and the data volume is not
APFS so there are no snapshots). It was deleted once and rebuilt:

- Our tools are copied in this directory, so they survive. The game-derived parts (executables, ELF,
  Ghidra project, dumps) are rebuilt by the setup steps above in a few minutes.
- Claude Code session logs (`~/.claude/projects/<project>/*.jsonl`) contain the full text of every
  file written and every edit, and can rebuild a lost file by replaying them in order. Resumed
  sessions repeat entries; deduplicate by `tool_use` id first.
- Specs live in `../`. Keep the workspace copy and this repository's copy in sync.

## Status

| Area | Spec | State |
|---|---|---|
| Combat experience (TACP + UFO2P) | `../combat-experience-spec.md` | Done, compared with OpenApoc; checked against the GOG build |
| Battle AI (TACP + UFO2P file handling) | `../battle-ai-spec.md` | First pass done on the GOG build (structure, files, model, cycle, grading); v1.0 twins found; model inputs, attack and psionic layers open (`../battle-ai-plan.md` Phase 1) |
| First infestation, UFO incursions, alien growth/movement, takeover, detection, city map choice (UFO2P) | `../first-infestation-spec.md` | Phase 1 of the plan done (A-G); Phase 2 implemented; checked against the GOG build |
| City vehicle AI (UFO2P) | `../vehicle-ai-spec.md` | Done on the GOG build, v1.0 twins found (profiles, cycle, targets, distance keeping, evasion, firing, accuracy, cloak, stasis, retreat, Overspawn); plan in `../vehicle-ai-plan.md` |

Address maps: [`ufo2p-map.md`](ufo2p-map.md), [`tacp-map.md`](tacp-map.md).

Next targets: Phases 1 and 2 of [`../first-mission-plan.md`](../first-mission-plan.md) are done
(2026-12-02; Phase 2 on branch `feat/og-alien-lifecycle`), so the first mission follows the original.
Reverse engineering continues with its Phase 3: target rules for incursion codes 5, 8 and 10 and
the vehicle mission types they become, the default UFO flight routine, UFOs returning to the stock,
and the open questions at the end of each spec.
