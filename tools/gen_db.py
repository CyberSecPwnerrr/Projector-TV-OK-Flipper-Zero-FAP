#!/usr/bin/env python3
import os
import struct
import sys

CATEGORIES = [
    ("Projectors", "Beamer", [
        "Epson", "BenQ", "Optoma", "ViewSonic", "Sony", "NEC", "Panasonic", "Acer",
        "LG", "Canon", "Maxell", "Hitachi", "Casio", "InFocus", "Vivitek", "Samsung",
        "Sharp", "Dell", "Philips", "Eiki", "Promethean", "SMART",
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
ORDERS = {"Projectors": CATEGORIES[0][2], "TVs": CATEGORIES[1][2]}
FOLDERS = ["Projectors", "TVs", "SoundBars", "Streaming_Devices", "Cable_Boxes", "DVD_Players"]
LAST = ["BrandUnknown", "Unknown", "Misc", "Miscellaneous"]
BUTTONS = [
    "ok okay enter select ok_enter enter/ok ok/enter center",
    "power pwr power_toggle on/off power_off off",
    "mute muting",
    "vol_up vol+ volume_up volup vol_+ volume+",
    "vol_dn vol- volume_down voldown vol_down vol_- volume-",
    "source input source/input inputs",
    "menu home",
    "back return exit",
    "up nav_up",
    "down nav_down",
    "left nav_left",
    "right nav_right",
]
PROTOCOLS = {"NEC", "NECext", "NEC42", "NEC42ext", "Samsung32", "RC5", "RC5X", "RC6",
             "SIRC", "SIRC15", "SIRC20", "Kaseikyo", "RCA", "Pioneer"}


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

def hexval(text):
    return int.from_bytes(bytes(int(x, 16) for x in text.split()), "little")


def decode(sig):
    if sig.get("type") == "parsed" and sig.get("protocol") in PROTOCOLS:
        return (sig["protocol"], hexval(sig["address"]), hexval(sig["command"]), ())
    if sig.get("type") == "raw":
        data = tuple(int(x) for x in sig["data"].split())
        freq = int(sig.get("frequency", 38000))
        duty = round(float(sig.get("duty_cycle", 0.33)) * 1000)
        if 4 <= len(data) <= 1024 and 10000 <= freq <= 56000 and 0 < duty <= 1000:
            if all(0 < t < 2**32 for t in data):
                return ("", freq, duty, data)
    return None


def similar(a, b):
    return all(abs(x - y) <= max(x, y) * 0.2 for x, y in zip(a, b))


def brand_order(folder, brand):
    rank = [b.lower() for b in ORDERS.get(folder, ORDERS["TVs"])]
    if brand in LAST:
        return (2, 0, brand.lower())
    if brand.lower() in rank:
        return (0, rank.index(brand.lower()), "")
    return (1, 0, brand.lower())


def scan(root, folder):
    base = os.path.join(root, folder)
    found = [{} for _ in BUTTONS]
    raws = [{} for _ in BUTTONS]
    lookup = {name: i for i, names in enumerate(BUTTONS) for name in names.split()}
    paths = []
    for dirpath, _, files in os.walk(base):
        paths += [os.path.join(dirpath, f) for f in files if f.lower().endswith(".ir")]
    paths.sort(key=lambda p: (brand_order(folder, os.path.relpath(p, base).split(os.sep)[0]), p))
    for path in paths:
        brand = os.path.relpath(path, base).split(os.sep)[0]
        brand = "Other" if brand.lower().endswith(".ir") else brand
        for sig in parse(path):
            button = lookup.get(sig["name"].lower().replace(" ", "_"))
            if button is None:
                continue
            try:
                key = decode(sig)
            except (KeyError, ValueError, OverflowError):
                continue
            if key is None or key in found[button]:
                continue
            if not key[0]:
                group = raws[button].setdefault((key[1], len(key[3])), [])
                if any(similar(key[3], other) for other in group):
                    continue
                group.append(key[3])
            found[button][key] = brand
    return found


def write(path, entries):
    offset = 8 + 4 * len(entries)
    offsets, body = [], []
    for (proto, a, b, data), brand in entries.items():
        record = struct.pack("<19sx11sxIIH", brand.encode()[:19], proto.encode(), a, b, len(data))
        record += struct.pack(f"<{len(data)}I", *data)
        offsets.append(offset)
        offset += len(record)
        body.append(record)
    with open(path, "wb") as f:
        f.write(b"PDB1" + struct.pack(f"<I{len(offsets)}I", len(offsets), *offsets))
        f.write(b"".join(body))


def main(irdb, out):
    os.makedirs(out, exist_ok=True)
    for c, folder in enumerate(FOLDERS):
        counts = []
        for b, entries in enumerate(scan(irdb, folder)):
            if entries:
                write(os.path.join(out, f"c{c}_b{b}.bin"), entries)
            counts.append(len(entries))
        print(folder, counts)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("usage: gen_db.py <Flipper-IRDB> files/db")
    main(sys.argv[1], sys.argv[2])
