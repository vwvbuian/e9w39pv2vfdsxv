#!/usr/bin/env python3
"""Fig. 9: row/column scalability on tpcds_3 and ncvoter_statewide.

Column subsets keep the first N columns of the CSV; row subsets keep the first
M rows.  They are deterministic prefixes, not random samples.  In the original
Project1 code the prefix was applied by truncating attri_size/rec_size right
after preprocessing; the same effect is obtained here with the MAX_COLS /
MAX_ROWS configuration keys.  For tpcds_3 (97 columns) the requested 100-column
point is capped at 97 and corresponds to the full relation.
"""
import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run, parse_stats, find_stats, write_row
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "fig9_scalability.csv")

def run_point(hyper, ds, cmax, axis, cols, rows):
    cfg = os.path.join(OUT, "configs", f"{ds}_{axis}_c{cols}_r{rows}.json")
    c = make_config(f"configs/{ds}.json", cfg, MAX_COLS=cols, MAX_ROWS=rows, SEED="42")
    stem = os.path.splitext(os.path.basename(c["FILE_NAME"]))[0]
    rc, wall = run([hyper, "-f", cfg])
    st = parse_stats(find_stats(stem))
    write_row(CSV, ["dataset", "axis", "cols", "rows", "wall_s", "total_time", "candidates", "minimal_afd"],
              [ds, axis, cols, rows, round(wall, 2), st.get("total_time", ""),
               st.get("candidates", ""), st.get("minimal_afd_size", st.get("lower_bound_afd", ""))])

def main():
    hyper = pick_binary("hyperafd")
    for ds, cmax in (("tpcds_3", 97), ("ncvoter_statewide", 67)):
        requested = list(range(20, 101, 5)) if ds == "tpcds_3" else list(range(20, 66, 5))
        for n in requested:
            run_point(hyper, ds, cmax, "col", min(n, cmax), 1000000)
        fixed = 80 if ds == "tpcds_3" else 50
        for pct in range(10, 101, 10):
            run_point(hyper, ds, cmax, "row", fixed, 1000000 * pct // 100)
    print("wrote", CSV)

if __name__ == "__main__":
    main()
