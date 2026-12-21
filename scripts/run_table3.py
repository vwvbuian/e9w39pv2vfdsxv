#!/usr/bin/env python3
"""Table 3: runtime and incompleteness on the twelve benchmark datasets.

Runs Hyper-AFD with the paper default configuration (alpha=0.01, CONF=999,
REFINER=99, i.e. the old source indices 14/13 = SIGNIFICANCE=14,
UNKNOWN_BOUND=13) and compares against GT/.  The Pyro/TANE baselines are run
with their paper flags when the binaries have been built (`make -C pyro_tane_cpp`).
"""
import json, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, run, parse_stats, find_stats, write_row

DATASETS = [
    ("adult", "adult"), ("spots", "spots"), ("fd-reduced-30", "fd-reduced-30"),
    ("diabetic_30c", "diabetic_30c"), ("ATOM", "ATOM"),
    ("STRUCT_SHEET_RANGE", "struct_sheet_range"), ("ncvoter", "ncvoter"),
    ("store_sales", "store_sales"), ("tpcds_1", "tpcds_1"),
    ("tpcds_2", "tpcds_2"), ("tpcds_3", "tpcds_3"),
    ("DITAG_FEATURE", "ditag_feature"),
]
OUT = os.path.join(ROOT, "results", "run_output")
CSV = os.path.join(OUT, "table3.csv")

def incomplete(gt, out_json):
    if not (os.path.exists(gt) and os.path.exists(out_json)):
        return ""
    p = subprocess.run([sys.executable, os.path.join(ROOT, "scripts", "compare_incomplete.py"), gt, out_json],
                       cwd=ROOT, stdout=subprocess.PIPE, text=True)
    for line in p.stdout.splitlines():
        parts = [x.strip() for x in line.split("|")]
        if len(parts) > 3 and parts[3].isdigit():
            return parts[3]
    return ""

def main():
    hyper, encoder = pick_binary("hyperafd"), pick_binary("encoder")
    pyro, tane = pick_binary("pyro"), pick_binary("tane")
    for cfg_name, gt_name in DATASETS:
        cfg_rel = os.path.join("configs", cfg_name + ".json")
        cfg = json.load(open(os.path.join(ROOT, cfg_rel), encoding="utf-8"))
        stem = os.path.splitext(os.path.basename(cfg["FILE_NAME"]))[0]
        rc, wall = run([hyper, "-f", cfg_rel])
        st = parse_stats(find_stats(stem))
        gt = os.path.join(ROOT, "GT", gt_name + ".json")
        inc = incomplete(gt, os.path.join(ROOT, stem + "_hyperafd.json"))
        write_row(CSV, ["dataset", "algorithm", "wall_s", "total_time", "sample_size",
                        "minimal_afd", "maximal_non_afd", "incomplete"],
                  [cfg_name, "hyperafd", round(wall, 2), st.get("total_time", ""),
                   st.get("sample_size", ""),
                   st.get("minimal_afd_size", st.get("lower_bound_afd", "")),
                   st.get("maximal_non_afd_size", st.get("over_bound_afd", "")), inc])
        # Baselines need the encoded (headerless, comma-separated, NULL-distinct) CSV.
        enc = os.path.join(ROOT, cfg.get("ENCODE_FILE_PATH", "").lstrip("./"))
        if (os.path.isfile(pyro) or os.path.isfile(tane)) and not os.path.exists(enc):
            run([encoder, "-f", cfg_rel])
        if os.path.isfile(pyro) and os.path.exists(enc):
            p = subprocess.run([pyro, "--input", enc, "--no-header", "--max-fd-error", "0.01",
                                "--no-keys"], cwd=ROOT, stdout=subprocess.PIPE,
                               stderr=subprocess.DEVNULL, text=True)
            open(os.path.join(ROOT, "results", "run_output", stem + "_pyro.txt"), "w").write(p.stdout)
        if os.path.isfile(tane) and os.path.exists(enc):
            p = subprocess.run([tane, "--input", enc, "--no-header", "--max-fd-error", "0.01",
                                "--fd-error-measure", "g1prime", "--no-keys"], cwd=ROOT,
                               stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
            open(os.path.join(ROOT, "results", "run_output", stem + "_tane.txt"), "w").write(p.stdout)
        print("done", cfg_name, "wall=%.2fs" % wall)
    print("wrote", CSV)

if __name__ == "__main__":
    main()
