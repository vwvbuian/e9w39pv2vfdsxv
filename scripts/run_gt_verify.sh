#!/usr/bin/env bash
# Generate a dual-NB ground-truth candidate, then post-hoc verify it:
#   1. every maximal non-AFD has exact error >= alpha;
#   2. every returned minimal AFD is valid and minimal.
# Usage: ./scripts/run_gt_verify.sh <config-name-without-.json> [data-dir]
set -euo pipefail
cd "$(dirname "$0")/.."
NAME="${1:?usage: run_gt_verify.sh <config-name> [data-dir]}"
DATA_DIR="${2:-Data}"
CFG="configs/ground_truth/${NAME}.json"
TMP="results/run_output/gt_${NAME}.json"
mkdir -p results/run_output
python - "$CFG" "$TMP" "$DATA_DIR" <<'PY'
import json, os, sys
cfg = json.load(open(sys.argv[1], encoding="utf-8"))
base = os.path.basename(cfg["FILE_NAME"])
cfg["FILE_NAME"] = os.path.join(sys.argv[3], base)
cfg["ENCODE_FILE_PATH"] = os.path.join("results", "run_output", "encode_" + os.path.splitext(base)[0] + ".csv")
json.dump(cfg, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=4)
PY
BIN="./hyperafd"; [ -x "$BIN" ] || BIN="./hyperafd.exe"
ACC="./accuracy_calculator"; [ -x "$ACC" ] || ACC="./accuracy_calculator.exe"
"$BIN" -f "$TMP"
STEM="$(python -c "import os,json;print(os.path.splitext(os.path.basename(json.load(open('$CFG'))['FILE_NAME']))[0])")"
BASE_CFG="configs/${NAME}.json"
"$ACC" -f "$BASE_CFG" --verify-afd "${STEM}_hyperafd.json"
"$ACC" -f "$BASE_CFG" --verify-non-afd "${STEM}_maximal_non_afd.json"
