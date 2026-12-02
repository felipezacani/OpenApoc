"""Compare the original's UFO production/incursion tables with OpenApoc's XML.

Usage: python3 -I ufo_tables.py UFO2P.elf OPENAPOC_GAMESTATE_DIR
"""
import struct
import sys
import xml.etree.ElementTree as ET

elf_path, xml_dir = sys.argv[1], sys.argv[2]
elf = open(elf_path, "rb").read()


def va(addr, size):
    off = addr - 0xD0000 + 0xC0000
    return elf[off:off + size]


TYPES = ["PROBE", "SCOUT", "TRANSPORTER", "FAST_ATTACK_SHIP", "DESTROYER",
         "ASSAULT_SHIP", "BOMBER", "ESCORT", "BATTLESHIP", "MOTHERSHIP"]
VT = {f"VEHICLETYPE_ALIEN_{t}": i for i, t in enumerate(TYPES)}

caps = struct.unpack("<10h", va(0xF396C, 20))
prod = [struct.unpack("<10h", va(0xF3980 + 20 * w, 20)) for w in range(16)]
cats = [struct.unpack("<10H", va(0xF3AC0 + 20 * w, 20)) for w in range(20)]
waves = []
for i in range(45):
    rec = va(0xDC758 + 42 * i, 42)
    types = struct.unpack_from("<3h", rec, 0)
    counts = struct.unpack_from("<3h", rec, 6)
    codes = struct.unpack_from("<3h", rec, 12)
    esc = struct.unpack_from("<3h", rec, 18)
    waves.append([(t, c, m, e) for t, c, m, e in zip(types, counts, codes, esc) if t != -1])


def vlist(node):
    out = [0] * 10
    if node is None:
        return out
    for e in node.findall("entry"):
        out[VT[e.find("first").text]] += int(e.find("second").text)
    return out


# --- production and caps
g = ET.parse(f"{xml_dir}/ufo_growth_lists.xml").getroot()
growth = {}
for e in g.findall("entry"):
    growth[e.find("key").text] = vlist(e.find("value/vehicleTypeList"))
print("caps  orig", list(caps))
print("caps  xml ", growth.get("UFO_GROWTH_LIMIT"))
for w in range(16):
    key = f"UFO_GROWTH_{w + 1}"
    x = growth.get(key)
    if x is None:
        key, x = "UFO_GROWTH_DEFAULT (no list for this week)", growth.get("UFO_GROWTH_DEFAULT")
    mark = "" if x == list(prod[w]) else "   <-- differs"
    print(f"week {w + 1:2d} orig {list(prod[w])} xml {x}{mark}")
print("xml default (weeks without a list):", growth.get("UFO_GROWTH_DEFAULT"))
print("orig weeks > 16 use week 16:", list(prod[15]))

# --- categories vs mission preference
p = ET.parse(f"{xml_dir}/ufo_mission_preference.xml").getroot()
pref = {}
for e in p.findall("entry"):
    pref[e.find("key").text] = sorted(x.text for x in e.findall("value/missionList/entry"))
print()
for w in range(20):
    key = f"UFO_MISSION_PREFERENCE_{w + 1}"
    print(f"week {w + 1:2d} orig cats {list(cats[w])}  xml {pref.get(key)}")
print("xml default:", pref.get("UFO_MISSION_PREFERENCE_DEFAULT"))

# --- waves vs incursions
inc = ET.parse(f"{xml_dir}/ufo_incursions.xml").getroot()
xml_inc = []
for e in inc.findall("entry"):
    v = e.find("value")
    xml_inc.append((e.find("key").text, v.find("primaryMission").text, int(v.find("priority").text),
                    vlist(v.find("primaryList")), vlist(v.find("escortList")),
                    vlist(v.find("attackList"))))
print()
for i, w in enumerate(waves):
    prim = [0] * 10
    escort = [0] * 10
    codes = set()
    for t, c, m, e in w:
        (escort if m == 11 else prim)[t] += c
        if m != 11:
            codes.add(m)
    hits = [k for k, mis, pr, pl, el, al in xml_inc
            if [a + b for a, b in zip(pl, al)] == prim and el == escort]
    print(f"wave {i:2d} codes {sorted(codes)} prim {prim} escort {escort} -> xml {hits}")
print()
for k, mis, pr, pl, el, al in xml_inc:
    print(k, mis, pr, "prim", pl, "esc", el, "att", al)
