#!/usr/bin/env python3
"""Fig. 5: significance level beta (CONF) sweep on tpcds_3.
beta values map to CONF_PRE levels: 0.2->E0, 0.15->E5, 0.1->N0, 0.05->N5,
0.01->N9, 0.001->N99, 0.0001->N999, 1e-12->NB.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run, parse_stats, find_stats, write_row
BETAS = ["0.2", "0.15", "0.1", "0.05", "0.01", "0.001", "0.0001", "1e-12"]
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "fig5_beta.csv")

def main():
    hyper = pick_binary("hyperafd")
    for beta in BETAS:
        cfg = os.path.join(OUT, "configs", f"tpcds_3_beta{beta}.json")
        make_config("configs/tpcds_3.json", cfg, CONF=beta, SEED="42")
        rc, wall = run([hyper, "-f", cfg])
        st = parse_stats(find_stats("tpcds_3"))
        write_row(CSV, ["beta", "wall_s", "total_time", "sample_size", "minimal_afd", "to_calculate"],
                  [beta, round(wall, 2), st.get("total_time", ""), st.get("sample_size", ""),
                   st.get("minimal_afd_size", st.get("lower_bound_afd", "")), st.get("to_calculate", "")])
    print("wrote", CSV)

if __name__ == "__main__":
    main()
