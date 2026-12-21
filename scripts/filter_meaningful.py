#!/usr/bin/env python3
"""Apply the Table 4 meaningful-AFD filters to a json_style_fileout JSON.

The input (``*_meaning.json``) is produced by Hyper-AFD when COLUMN_NAMES_FILE
is set: each entry has lhs, rhs (column names with indices), sup, err and
filter_by, where filter_by comes from fdfilter::filter (empty = pass).
Rule used for Table 4:
  * confidence >= 0.9, i.e. err/sup <= 0.1 (``_by_related_err`` otherwise);
  * pass the support-based filter ``_by_sup_func`` (see fdfilter::filter3);
  * drop near-constant RHS attributes ca_country, d_holiday, d_following_holiday.
Support is also used to sort entries descending for manual inspection.
"""
import argparse, gzip, json

EXCLUDED_RHS = ("ca_country", "d_holiday", "d_following_holiday")

def open_json(path):
    if path.endswith(".gz"):
        return json.load(gzip.open(path, "rt", encoding="utf-8"))
    return json.load(open(path, encoding="utf-8"))

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--exclude-rhs", default=",".join(EXCLUDED_RHS))
    args = ap.parse_args()
    blocked = [x.strip() for x in args.exclude_rhs.split(",") if x.strip()]
    data = open_json(args.input)
    out = []
    for e in data:
        sup = e.get("sup", 0.0)
        keep_rhs, keep_err = [], []
        for i, rhs in enumerate(e.get("rhs", [])):
            fb = e.get("filter_by", [""] * len(e["rhs"]))
            reason = fb[i] if i < len(fb) else ""
            err = e.get("err", [0.0] * len(e["rhs"]))[i]
            if reason != "":
                continue
            if sup <= 0 or err / sup > 0.1:
                continue
            if any(t in rhs for t in blocked):
                continue
            keep_rhs.append(rhs); keep_err.append(err)
        if keep_rhs:
            out.append({"lhs": e["lhs"], "rhs": keep_rhs, "err": keep_err, "sup": sup})
    out.sort(key=lambda x: x.get("sup", 0.0), reverse=True)
    json.dump(out, open(args.output, "w", encoding="utf-8"), ensure_ascii=False)
    print(f"kept {len(out)} / {len(data)} AFD entries -> {args.output}")

if __name__ == "__main__":
    main()
