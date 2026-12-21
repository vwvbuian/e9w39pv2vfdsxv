#!/usr/bin/env python3
import json, sys

def load(path):
    with open(path, 'r', encoding='utf-8') as f:
        data = json.load(f)
    pairs = {}
    dups = 0
    for e in data:
        lhs = tuple(sorted(e["lhs"]))
        for r in e["rhs"]:
            k = (lhs, r)
            if k in pairs:
                dups += 1
            pairs[k] = e.get("err")
    return pairs, dups, len(data)

def main(a, b):
    pa, da, na = load(a)
    pb, db, nb = load(b)
    ka, kb = set(pa), set(pb)
    only_a = ka - kb
    only_b = kb - ka
    print(f"A = {a}")
    print(f"B = {b}")
    print(f"A: entries={na} pairs={len(ka)} dup={da}")
    print(f"B: entries={nb} pairs={len(kb)} dup={db}")
    print(f"intersection = {len(ka & kb)}")
    print(f"only in A (new output) = {len(only_a)}")
    print(f"only in B (golden)     = {len(only_b)}")
    if only_a:
        print("  -- only A sample (<=15):")
        for k in sorted(only_a)[:15]:
            print("    lhs", k[0], "-> rhs", k[1], "err", pa[k])
    if only_b:
        print("  -- only B sample (<=15):")
        for k in sorted(only_b)[:15]:
            print("    lhs", k[0], "-> rhs", k[1], "err", pb[k])
    print("MATCH" if not only_a and not only_b else "DIFF")

if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
