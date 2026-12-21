#!/usr/bin/env python3
"""Shared helpers for the experiment driver scripts."""
import json, os, re, subprocess, sys, time, glob

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def pick_binary(name):
    for cand in (os.path.join(ROOT, name + ".exe"), os.path.join(ROOT, name),
                 os.path.join(ROOT, "pyro_tane_cpp", name + ".exe"),
                 os.path.join(ROOT, "pyro_tane_cpp", name)):
        if os.path.isfile(cand):
            return cand
    return os.path.join(ROOT, name)

def make_config(base_config, out_path, **overrides):
    with open(os.path.join(ROOT, base_config), encoding="utf-8") as f:
        cfg = json.load(f)
    cfg.update(overrides)
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(cfg, f, ensure_ascii=False, indent=4)
    return cfg

def run(cmd, capture=True):
    t0 = time.time()
    p = subprocess.run(cmd, cwd=ROOT, stdout=subprocess.PIPE if capture else None,
                       stderr=subprocess.STDOUT, text=True)
    wall = time.time() - t0
    if capture and p.stdout:
        sys.stdout.write(p.stdout)
    return p.returncode, wall

def parse_stats(path):
    out = {}
    if not os.path.isfile(path):
        return out
    text = open(path, encoding="utf-8", errors="ignore").read()
    for key in ("column_size", "rec_size", "to_calculate", "candidates", "agr_size", "sample_size",
                "minimal_afd_size", "maximal_non_afd_size", "lower_bound_afd", "over_bound_afd",
                "total_time"):
        m = re.search(key + r":([0-9.eE+\-]+)", text)
        if m: out[key] = m.group(1)
    for key in ("sampler", "enumerator", "auditor", "hitting_sets", "refiner", "rejection_auditor",
                "fas-sampler", "hypergraph-sampler"):
        m = re.search(r"\|[^|,:]*" + re.escape(key) + r"[^:]*:([0-9.eE+\-]+)", text)
        if m: out[key] = m.group(1)
    return out

def output_names(config_path):
    cfg = json.load(open(os.path.join(ROOT, config_path), encoding="utf-8"))
    stem = os.path.splitext(os.path.basename(cfg["FILE_NAME"]))[0]
    return stem, os.path.join(ROOT, stem + "_hyperafd.json"), os.path.join(ROOT, stem + "_stati_*.txt")

def find_stats(stem):
    files = sorted(glob.glob(os.path.join(ROOT, stem + "_stati_*.txt")), key=os.path.getmtime)
    return files[-1] if files else ""

def write_row(csv_path, header, row):
    os.makedirs(os.path.dirname(csv_path), exist_ok=True)
    new = not os.path.exists(csv_path)
    with open(csv_path, "a", encoding="utf-8") as f:
        if new: f.write(",".join(header) + "\n")
        f.write(",".join(str(x) for x in row) + "\n")
