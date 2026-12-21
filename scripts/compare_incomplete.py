#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Compare candidate AFD json files against a golden json, computing incomplete/overfit.

Usage:
    python3 compare_incomplete.py <golden.json> <candidate.json> [more.json ...]
    python3 compare_incomplete.py <golden.json> "dir/prefix*_default.json"

For each candidate:
    incomplete   = |golden_pairs| - |golden_pairs & cand_pairs|   (missed by candidate)
    incomplete%  = 100 * incomplete / |golden_pairs|
    overfit      = |cand_pairs - golden_pairs|
Stats (total_time/auditor/...) are auto-loaded from the sibling *_stati*.txt if present.
"""
import json, sys, os, glob, re

def load_pairs(path):
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    s = set()
    for e in data:
        lhs = tuple(sorted(e.get("lhs", [])))
        for r in e.get("rhs", []):
            s.add((lhs, r))
    return s

def find_stats(json_path):
    d, b = os.path.dirname(json_path), os.path.basename(json_path)
    cand = []
    # <data>_ours...json -> <data>_stati...txt
    m = re.match(r"^(.*?)_ours(.*)\.json$", b)
    if m:
        cand.append(os.path.join(d, f"{m.group(1)}_stati{m.group(2)}.txt"))
    cand.append(os.path.join(d, b[:-5] + ".txt"))
    for c in cand:
        if os.path.exists(c):
            return c
    return None

def stat(path, key):
    if not path: return ""
    t = open(path, encoding="utf-8", errors="ignore").read()
    m = re.search(rf"\|{re.escape(key)}::([0-9.eE+-]+)", t)
    if m: return m.group(1)
    m = re.search(rf"\b{re.escape(key)}:([0-9.eE+-]+)", t)
    return m.group(1) if m else ""

def main(argv):
    if len(argv) < 2:
        print(__doc__); return 1
    golden = argv[0]
    cands = []
    for a in argv[1:]:
        g = glob.glob(a)
        cands.extend(g if g else [a])
    G = load_pairs(golden)
    print(f"golden = {golden}   |golden pairs| = {len(G)}")
    print()
    hdr = f"{'candidate':>52} | {'produced':>9} | {'inter':>8} | {'incomplete':>10} | {'inc%':>8} | {'overfit':>8} | {'total_s':>9} | {'auditor_s':>9}"
    print(hdr); print("-"*len(hdr))
    for c in cands:
        if not os.path.exists(c):
            print(f"{os.path.basename(c):>52} | MISSING"); continue
        P = load_pairs(c)
        inter = len(G & P)
        inc = len(G) - inter
        over = len(P - G)
        incp = 100.0*inc/len(G) if G else 0.0
        st = find_stats(c)
        print(f"{os.path.basename(c):>52} | {len(P):>9} | {inter:>8} | {inc:>10} | {incp:>7.4f}% | {over:>8} | {stat(st,'total_time'):>9} | {stat(st,'auditor'):>9}")
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
