#!/usr/bin/env python3
"""Extract every OK/Enter/Select button of the Flipper-IRDB projector and TV
remotes, deduplicate them per category and write them, most common brands
first, to signals.h.

Usage: gen_signals.py <Flipper-IRDB> <out signals.h>
"""
import os, sys

# Rough worldwide market order (units). Brands not listed follow
# alphabetically, BrandUnknown/Unknown come last.
CATEGORIES = [
    ("Projectors", "Beamer", [
        "Epson", "BenQ", "Optoma", "ViewSonic", "Sony", "NEC", "Panasonic", "Acer",
        "LG", "Canon", "Maxell", "Hitachi", "Casio", "InFocus", "Vivitek", "Samsung",
        "Sharp", "Dell", "Philips", "Eiki", "Promethean", "SMART",
        # popular budget home projectors
        "Yaber", "Vankyo", "Anker", "WiMiUS", "Wanbo", "Groview", "Apeman", "TopVisionTec",
        "NexiGo", "Gaimoo", "AuKing", "ABOX", "Jinhoo", "Artlii", "Vamvo", "TOPTRO",
    ]),
    ("TVs", "TV", [
        "Samsung", "LG", "TCL", "Hisense", "Sony", "Xiaomi", "Philips", "Panasonic",
        "Sharp", "Toshiba", "Vizio", "Skyworth", "Haier", "Grundig", "Telefunken",
        "Hitachi", "Medion", "Thomson", "JVC", "Insignia", "RCA", "Funai", "Sanyo",
        "Element", "Westinghouse", "Magnavox", "Emerson", "Sceptre", "Onn", "Dynex",
        "Metz", "Loewe", "Bush", "Polaroid", "Strong", "Nokia",
    ]),
]
LAST = ["BrandUnknown", "Unknown", "Hotels", "Misc", "Miscellaneous"]

# Button names (lower case) that confirm a menu entry, best guesses first.
NAMES = {
    "ok": 0, "okay": 0, "ok_enter": 0, "enter_ok": 0, "enter/ok": 0, "ok/enter": 0,
    "nav_ok": 0, "set_ok": 0, "menu_ok": 0, "dpad_ok": 0, "ok_select": 0,
    "enter": 1, "ent": 1, "select": 1, "sel": 1, "center": 1, "centr": 1, "centre": 1,
    "ok_alt": 2, "enter_lc": 2, "enter_dpad": 2, "click_enter": 2, "mode_enter": 3,
}

def parse(path):
    sigs, cur = [], None
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                if cur: sigs.append(cur); cur = None
                continue
            k, _, v = line.partition(":")
            k, v = k.strip(), v.strip()
            if k == "name":
                if cur: sigs.append(cur)
                cur = {"name": v}
            elif cur is not None:
                cur[k] = v
    if cur: sigs.append(cur)
    return sigs

def hexval(s):
    b = [int(x, 16) for x in s.split()]
    return sum(x << (8 * i) for i, x in enumerate(b))

PROTO_C = {"NEC": "InfraredProtocolNEC", "NECext": "InfraredProtocolNECext",
           "NEC42": "InfraredProtocolNEC42", "NEC42ext": "InfraredProtocolNEC42ext",
           "Samsung32": "InfraredProtocolSamsung32", "RC5": "InfraredProtocolRC5",
           "RC5X": "InfraredProtocolRC5X", "RC6": "InfraredProtocolRC6",
           "SIRC": "InfraredProtocolSIRC", "SIRC15": "InfraredProtocolSIRC15",
           "SIRC20": "InfraredProtocolSIRC20", "Kaseikyo": "InfraredProtocolKaseikyo",
           "RCA": "InfraredProtocolRCA", "Pioneer": "InfraredProtocolPioneer"}

def collect(root, order):
    brands = sorted(d for d in os.listdir(root) if os.path.isdir(os.path.join(root, d)))
    rank = {b.lower(): i for i, b in enumerate(order)}
    def brand_key(b):
        if b in LAST: return (2, LAST.index(b), "")
        return (0, rank[b.lower()], "") if b.lower() in rank else (1, 0, b.lower())
    brands.sort(key=brand_key)
    entries, n = {}, 0
    for brand in brands:
        files = []
        for dp, _, fns in os.walk(os.path.join(root, brand)):
            files += [os.path.join(dp, f) for f in fns if f.endswith(".ir")]
        for path in sorted(files):
            for s in parse(path):
                pri = NAMES.get(s["name"].strip().lower())
                if pri is None: continue
                try:
                    if s.get("type") == "parsed":
                        if s.get("protocol") not in PROTO_C: continue
                        key = ("p", s["protocol"], hexval(s["address"]), hexval(s["command"]))
                    elif s.get("type") == "raw":
                        data = tuple(int(x) for x in s["data"].split())
                        if len(data) < 4 or len(data) > 1024: continue
                        key = ("r", int(s.get("frequency", 38000)), float(s.get("duty_cycle", 0.33)), data)
                    else:
                        continue
                except (KeyError, ValueError):
                    continue
                e = entries.get(key)
                if e is None:
                    entries[key] = e = {"key": key, "brand": brand, "bk": brand_key(brand),
                                        "pri": pri, "count": 0, "first": n}
                    n += 1
                e["count"] += 1
                e["pri"] = min(e["pri"], pri)
    # Inside a brand: real OK names first, then codes shared by more remotes.
    return sorted(entries.values(), key=lambda e: (e["bk"], e["pri"], -e["count"], e["first"]))

def main(irdb, out):
    brands, sigs, cats = [], [], []
    for folder, label, order in CATEGORIES:
        c = collect(os.path.join(irdb, folder), order)
        cats.append((label, len(sigs), len(sigs) + len(c)))
        for e in c:
            if e["brand"] not in brands: brands.append(e["brand"])
        sigs += c
        print(f"{label}: {len(c)} unique codes ({sum(e['count'] for e in c)} buttons), "
              f"{len({e['brand'] for e in c})} brands, raw={sum(1 for e in c if e['key'][0] == 'r')}")
        print("  " + ", ".join(dict.fromkeys(e["brand"] for e in c)))

    L = ["/* Generated by tools/gen_signals.py from Flipper-IRDB. Do not edit. */",
         "#pragma once", "#include <stdint.h>",
         '#include "../../lib/infrared/encoder_decoder/infrared.h"', "",
         "typedef struct {", "    uint16_t brand;", "    uint8_t raw; /* 0 = parsed, 1 = raw */",
         "    InfraredProtocol protocol;", "    uint32_t address;", "    uint32_t command;",
         "    uint32_t frequency;", "    float duty_cycle;", "    const uint32_t* timings;",
         "    uint16_t timings_cnt;", "} PoSignal;", "",
         "typedef struct {", "    const char* name;", "    uint32_t start;", "    uint32_t end;",
         "} PoCategory;", ""]
    L.append("static const char* const po_brands[] = {")
    L += [f'    "{b}",' for b in brands]
    L.append("};\n")
    L.append("static const PoCategory po_categories[] = {")
    L += [f'    {{"{n}", {a}, {b}}},' for n, a, b in cats]
    L.append("};")
    L.append(f"#define PO_CATEGORY_COUNT {len(cats)}\n")
    for i, e in enumerate(sigs):
        if e["key"][0] == "r":
            L.append(f"static const uint32_t po_raw_{i}[] = {{{', '.join(map(str, e['key'][3]))}}};")
    L.append("\nstatic const PoSignal po_signals[] = {")
    for i, e in enumerate(sigs):
        bi = brands.index(e["brand"]); k = e["key"]
        if k[0] == "p":
            L.append(f"    {{{bi}, 0, {PROTO_C[k[1]]}, 0x{k[2]:X}, 0x{k[3]:X}, 0, 0, NULL, 0}},")
        else:
            L.append(f"    {{{bi}, 1, InfraredProtocolUnknown, 0, 0, {k[1]}, {k[2]}f, po_raw_{i}, {len(k[3])}}},")
    L.append("};\n")
    L.append("#define PO_SIGNAL_COUNT (sizeof(po_signals) / sizeof(po_signals[0]))")
    open(out, "w").write("\n".join(L) + "\n")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
