#!/usr/bin/env python3
"""Dump the original research table (UFO2P) with names, decoded as the GOG build reads it.

Usage: tools/research_table.py bin/UFO2P.EXE

Layout of one 28-byte record (from the availability check, GOG 0xAB240):
 +0 lab size, +1 item combination mode, +2 tech combination mode,
 +3..+5 item kinds, +6/+8/+0xA item ids, +0xC/+0xE/+0x10 tech ids,
 +0x12 score, +0x14 man-hours, +0x18 lab type, +0x19 ufopaedia group, +0x1A ufopaedia entry.
"""
import struct
import sys

# File offsets of the v1.0 UFO2P.EXE, as OpenApoc's extractor uses them
RESEARCH = (0x13EE80, 0x13F954)
RESEARCH_NAMES = (0x14E3BA, 0x14EA20)
AGENT_EQUIPMENT_NAMES = (1349488, 1351088)
VEHICLE_EQUIPMENT_NAMES = (1353641, 1354564)
AGENT_TYPE_NAMES = (1391631, 1392288)
VEHICLE_NAMES = (0x1495A2, 0x14976E)

MODES = {0: "ALL", 1: "ANY", 2: "(A&B)|C", 3: "(A|B)&C", 4: "NEVER"}
KINDS = {0: "veq", 1: "aeq", 2: "k2", 3: "alien", 0xFF: None}


def strtab(data, rng):
    return data[rng[0]:rng[1] + 1].split(b"\0")


def main():
    data = open(sys.argv[1], "rb").read()
    names = [s.decode("latin-1") for s in strtab(data, RESEARCH_NAMES)]
    tabs = {
        "veq": strtab(data, VEHICLE_EQUIPMENT_NAMES),
        "aeq": strtab(data, AGENT_EQUIPMENT_NAMES),
        "alien": strtab(data, AGENT_TYPE_NAMES),
        "k2": strtab(data, VEHICLE_NAMES),
    }
    raw = data[RESEARCH[0]:RESEARCH[1]]
    for i in range(len(raw) // 28):
        r = struct.unpack_from("<BBBBBBHHHHHHHIBBH", raw, i * 28)
        lab, imode, tmode = r[0], r[1], r[2]
        kinds, items, techs = r[3:6], r[6:9], r[9:12]
        score, hours, group, pgroup, pentry = r[12:17]
        it = []
        for k, v in zip(kinds, items):
            kind = KINDS.get(k, "k%d" % k)
            if kind is None:
                it.append("-")
            else:
                tab = tabs.get(kind)
                nm = tab[v].decode("latin-1") if tab and v < len(tab) else "?"
                it.append("%s#%d:%s" % (kind, v, nm))
        te = ["-" if t == 0xFFFF else "%d:%s" % (t, names[t]) for t in techs]
        print("%2d %-32s %s lab=%s hrs=%d score=%d paedia=%d/%d" % (
            i, names[i], "BIO" if group == 0 else "PHY" if group == 1 else group,
            "L" if lab else "S", hours, score, pgroup, pentry))
        print("   items %-7s %s" % (MODES.get(imode, imode), " | ".join(it)))
        print("   techs %-7s %s" % (MODES.get(tmode, tmode), " | ".join(te)))


if __name__ == "__main__":
    main()
