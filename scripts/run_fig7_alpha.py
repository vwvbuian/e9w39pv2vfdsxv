#!/usr/bin/env python3
"""Fig. 7: error threshold alpha sweep on diabetic_30c (Hyper-AFD and Pyro)."""
import os, sys, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run, parse_stats, find_stats, write_row
ALPHAS = ["0.001", "0.003", "0.005", "0.01", "0.03", "0.05", "0.1"]
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "fig7_alpha.csv")

def main():
    hyper = pick_binary("hyperafd")
    pyro = pick_binary("pyro")
    for a in ALPHAS:
        cfg = os.path.join(OUT, "configs", f"diabetic_30c_alpha{a}.json")
        make_config("configs/diabetic_30c.json", cfg, THRESHOLD=float(a), SEED="42")
        rc, wall = run([hyper, "-f", cfg])
        st = parse_stats(find_stats("diabetic_30c"))
        inc = ""
        gt = os.path.join(ROOT, "GT", "alpha", f"diabetic_30c_{a}.json")
        out_json = os.path.join(ROOT, "diabetic_30c_hyperafd.json")
        if os.path.exists(gt) and os.path.exists(out_json):
            p = subprocess.run([sys.executable, os.path.join(ROOT, "scripts", "compare_incomplete.py"), gt, out_json],
                               cwd=ROOT, stdout=subprocess.PIPE, text=True)
            for line in p.stdout.splitlines():
                parts = [x.strip() for x in line.split("|")]
                if len(parts) > 3 and parts[3].isdigit(): inc = parts[3]
        write_row(CSV, ["alpha", "wall_s", "total_time", "sample_size", "minimal_afd", "to_calculate", "incomplete"],
                  [a, round(wall, 2), st.get("total_time", ""), st.get("sample_size", ""),
                   st.get("minimal_afd_size", st.get("lower_bound_afd", "")),
                   st.get("to_calculate", ""), inc])
    print("wrote", CSV)

if __name__ == "__main__":
    main()
