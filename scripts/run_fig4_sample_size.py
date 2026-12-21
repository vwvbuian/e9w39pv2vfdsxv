#!/usr/bin/env python3
"""Fig. 4: impact of fixed agree-set sample size on tpcds_1, tpcds_2, tpcds_3."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run, parse_stats, find_stats, write_row
SAMPLES = [100000, 1000000, 2000000, 4000000, 8000000, 16000000]
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "fig4_sample_size.csv")

def main():
    hyper = pick_binary("hyperafd")
    for ds in ("tpcds_1", "tpcds_2", "tpcds_3"):
        for n in SAMPLES:
            cfg = os.path.join(OUT, "configs", f"{ds}_fixed{n}.json")
            make_config(f"configs/{ds}.json", cfg, FIXED_SAMPLE=str(n), SEED="42")
            stem = ds
            rc, wall = run([hyper, "-f", cfg])
            st = parse_stats(find_stats(stem))
            write_row(CSV, ["dataset", "fixed_sample", "sample_size", "wall_s", "total_time",
                            "to_calculate", "minimal_afd"],
                      [ds, n, st.get("sample_size", ""), round(wall, 2), st.get("total_time", ""),
                       st.get("to_calculate", ""), st.get("minimal_afd_size", st.get("lower_bound_afd", ""))])
    print("wrote", CSV)

if __name__ == "__main__":
    main()
