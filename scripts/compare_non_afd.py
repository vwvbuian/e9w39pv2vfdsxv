#!/usr/bin/env python3
"""Compare two maximal non-AFD JSON files (lhs/rhs format).

Usage: compare_non_afd.py reference.json candidate.json
Prints produced, missing (in reference but not candidate), and extra.
"""
import json, sys

def load_pairs(path):
    data = json.load(open(path, encoding="utf-8"))
    out = set()
    for e in data:
        lhs = tuple(sorted(e.get("lhs", [])))
        for r in e.get("rhs", []):
            out.add((lhs, r))
    return out

def main(argv):
    if len(argv) != 2:
        print(__doc__); return 1
    ref, cand = load_pairs(argv[0]), load_pairs(argv[1])
    missing = len(ref - cand); extra = len(cand - ref); inter = len(ref & cand)
    print(f"reference={len(ref)} produced={len(cand)} intersection={inter}")
    print(f"missing={missing}")
    print(f"extra={extra}")
    print(f"incomplete_pct={100.0*missing/len(ref) if ref else 0:.4f}")
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
