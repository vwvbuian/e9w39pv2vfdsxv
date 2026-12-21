#!/usr/bin/env python3
"""Fig. 8: runtime breakdown extracted from the twelve *_stati_*.txt files."""
import os, sys, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, parse_stats, write_row
OUT = os.path.join(ROOT, "results", "run_output", "fig8_runtime_breakdown.csv")

def main():
    files = sorted(glob.glob(os.path.join(ROOT, "results", "raw_logs", "r12_*_stati.txt")))
    for f in files:
        st = parse_stats(f)
        write_row(OUT, ["dataset", "sampler", "enumerator", "auditor", "hitting_sets", "refiner", "total_time"],
                  [os.path.basename(f).replace("r12_", "").replace("_stati.txt", ""),
                   st.get("sampler", ""), st.get("enumerator", ""), st.get("auditor", ""),
                   st.get("hitting_sets", ""), st.get("refiner", ""), st.get("total_time", "")])
    print("wrote", OUT)

if __name__ == "__main__":
    main()
