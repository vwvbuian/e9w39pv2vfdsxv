#!/usr/bin/env python3
"""Table 4: run Hyper-AFD with column names (so filter_by is emitted) and
apply the meaningful-AFD filters.  Column-name files are in column_names/."""
import json, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from _common import ROOT, pick_binary, make_config, run
COLFILES = {
    "tpcds_1": "column_names/tabColumn_inv_join_w_i_d.txt",
    "tpcds_2": "column_names/tabColumn_cc_join_ss_full_dim.txt",
    "tpcds_3": "column_names/tabColumn_ss_join_i_hd_cd_t_d.txt",
    "advwork": "column_names/tabColumn_advwork.txt",
}
OUT = os.path.join(ROOT, "results", "run_output")

def main():
    hyper = pick_binary("hyperafd")
    for ds, colfile in COLFILES.items():
        cfg = os.path.join(OUT, "configs", f"{ds}_meaning.json")
        base = f"configs/{ds}.json"
        if not os.path.exists(os.path.join(ROOT, base)):
            base = "configs/advwork.json"
        make_config(base, cfg, COLUMN_NAMES_FILE=colfile, SEED="42")
        run([hyper, "-f", cfg])
        stem = os.path.splitext(os.path.basename(json.load(open(cfg, encoding="utf-8"))["FILE_NAME"]))[0]
        meaning = os.path.join(ROOT, stem + "_hyperafd.json")
        filtered = os.path.join(OUT, f"{ds}_filtered.json")
        subprocess.run([sys.executable, os.path.join(ROOT, "scripts", "filter_meaningful.py"),
                        meaning, filtered], cwd=ROOT)
    print("done")

if __name__ == "__main__":
    main()
