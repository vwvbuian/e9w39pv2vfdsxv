#!/usr/bin/env python3
"""Fig. 6: refiner trigger threshold gamma (REFINER) on diabetic_30c, sample
sizes 1e3..1e6. The Z-test (CONF) is fixed at NB (beta=1e-12, near-exact
verification of every candidate), so the only variable is the refiner
threshold gamma. Missing maximal non-AFDs are measured against the dual-NB
reference (`configs/ground_truth/diabetic_30c.json`): this is the refiner's
recall of maximal non-AFDs, excluding Z-test interference.
"""
import os, sys, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run, parse_stats, find_stats, write_row
SAMPLES = [1000, 10000, 100000, 1000000]
GAMMAS = [("0.99", "99"), ("0.9", "90"), ("0.8", "80")]
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "fig6_gamma.csv")
REF = os.path.join(ROOT, "results", "run_output", "diabetic_30c_maximal_non_afd_ref.json")

def ensure_ref(hyper):
    if os.path.exists(REF):
        return
    cfg = os.path.join(OUT, "configs", "diabetic_30c_gt.json")
    make_config("configs/ground_truth/diabetic_30c.json", cfg)
    run([hyper, "-f", cfg])
    src = os.path.join(ROOT, "diabetic_30c_maximal_non_afd.json")
    if os.path.exists(src):
        os.replace(src, REF)

def main():
    hyper = pick_binary("hyperafd")
    ensure_ref(hyper)
    for n in SAMPLES:
        for label, sn in GAMMAS:
            cfg = os.path.join(OUT, "configs", f"diabetic_30c_n{n}_g{label}.json")
            make_config("configs/ground_truth/diabetic_30c.json", cfg,
                        FIXED_SAMPLE=str(n), REFINER=sn, CONF="NB", SEED="42",
                        DUMP_MAXIMAL_NON_AFD="TRUE")
            rc, wall = run([hyper, "-f", cfg])
            st = parse_stats(find_stats("diabetic_30c"))
            missing = ""
            non_afd = os.path.join(ROOT, "diabetic_30c_maximal_non_afd.json")
            if os.path.exists(non_afd) and os.path.exists(REF):
                p = subprocess.run([sys.executable, os.path.join(ROOT, "scripts", "compare_non_afd.py"), REF, non_afd],
                                   cwd=ROOT, stdout=subprocess.PIPE, text=True)
                for line in p.stdout.splitlines():
                    if line.startswith("missing="): missing = line.split("=")[1]
            write_row(CSV, ["sample", "gamma", "wall_s", "total_time", "minimal_afd", "missing_maximal_non_afd"],
                      [n, label, round(wall, 2), st.get("total_time", ""),
                       st.get("minimal_afd_size", st.get("lower_bound_afd", "")), missing])
    print("wrote", CSV)

if __name__ == "__main__":
    main()
