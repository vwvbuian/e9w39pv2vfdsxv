#!/usr/bin/env bash
# Fig. 10: peak memory (Linux /usr/bin/time -v) for Hyper-AFD and Pyro on
# diabetic_30c, ditag_feature, tpcds_1, store_sales.
# In the paper, Hyper-AFD ran on Windows and was measured with the maximum
# WorkingSet64 sampled by PowerShell (see run_fig10_memory.ps1); Pyro was a
# WSL/Linux ELF measured with /usr/bin/time -v (Maximum resident set size).
# Both numbers are peak resident memory in MB but come from different OS APIs.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=results/run_output/fig10_memory.csv
mkdir -p results/run_output
echo "dataset,algorithm,wall_s,peak_rss_mb,afd" > "$OUT"
run_one() {
  local ds="$1" cfg="$2" alg="$3" bin="$4"
  local tf="/tmp/mem_${ds}_${alg}.time" out="/tmp/mem_${ds}_${alg}.out"
  local t0=$(date +%s.%N)
  /usr/bin/time -v -o "$tf" "$bin" $5 > "$out" 2>/dev/null || true
  local t1=$(date +%s.%N)
  local rss_kb=$(grep -oP 'Maximum resident set size \(kbytes\): \K[0-9]+' "$tf" | head -1 || echo 0)
  local afd=$(grep -c '^AFD:' "$out" || true)
  echo "$ds,$alg,$(awk -v a=$t0 -v b=$t1 'BEGIN{printf "%.2f", b-a}'),$((rss_kb/1024)),$afd" >> "$OUT"
}
for ds in diabetic_30c DITAG_FEATURE tpcds_1 store_sales; do
  cfg="results/run_output/configs/${ds}_mem.json"
  python - "$ds" "$cfg" <<'PY'
import json,os,sys
ds=sys.argv[1]; out=sys.argv[2]
cfg=json.load(open(f"configs/{ds}.json",encoding="utf-8"))
cfg["SEED"]="42"
os.makedirs(os.path.dirname(out),exist_ok=True)
json.dump(cfg,open(out,"w",encoding="utf-8"),ensure_ascii=False,indent=4)
PY
  [ -x ./hyperafd ] && run_one "$ds" "$cfg" hyperafd ./hyperafd "-f $cfg"
  enc=$(python -c "import json;print(json.load(open('$cfg'))['ENCODE_FILE_PATH'].lstrip('./'))")
  if [ -x ./pyro_tane_cpp/pyro ] && [ -f "$enc" ]; then
    run_one "$ds" "$cfg" pyro ./pyro_tane_cpp/pyro "--input $enc --no-header --max-fd-error 0.01 --no-keys"
  fi
done
echo "wrote $OUT"
