#!/bin/bash
# 单点验证: tpcds_3 (=ss_join) SIGNIFICANCE=14, UNKNOWN_BOUND=14, alpha=0.01
# 对比昨天 sig_sweep.log: sig=14 wall=1826.4s total_time=1782.71s whole=258789 incomplete=17
set -u
EXE=/mnt/d/project/Fd/Project1/x64/Release
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
ALPHA=$BASE/alpha
GT_JSON=$BASE/ground_truth/ss_join_i_hd_cd_t_d_ours_default.json
STATS="$ALPHA/tpcds_3_stati0.01_default.txt"
OUT=/mnt/d/project/Fd/Project1/logs/tpcds3_sig14_check.log
TIMEOUT="${TIMEOUT:-4200}"   # 70 min 兜底

GT=$(python3 -c "import json;d=json.load(open('$GT_JSON',encoding='utf-8'));print(sum(len(e.get('rhs',[])) for e in d))")
rm -f "$STATS" "$ALPHA/tpcds_3_ours0.01_default.json"
t0=$(date +%s.%N)
cd "$EXE"
cmd.exe /c "Project1.exe tpcds_3 ss_join_i_hd_cd_t_d_encode 0 0.01 14 14" > /dev/null 2>&1 &
pid=$!
ok=0
el=0
while [ "$el" -lt "$TIMEOUT" ]; do
  if [ -f "$STATS" ] && grep -q 'whole:' "$STATS" 2>/dev/null; then ok=1; break; fi
  sleep 5; el=$((el+5))
done
cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
kill -9 "$pid" 2>/dev/null
t1=$(date +%s.%N)
wall=$(awk -v a=$t0 -v b=$t1 'BEGIN{printf "%.1f", b-a}')
{
  echo "GT(单RHS)=$GT"
  if [ "$ok" = "1" ]; then
    whole=$(grep -o 'whole:[0-9]*' "$STATS" | cut -d: -f2)
    unfit=$(grep -o 'unfit:[0-9]*' "$STATS" | cut -d: -f2)
    tt=$(grep -o 'total_time:[0-9.]*' "$STATS" | cut -d: -f2)
    cand=$(grep -o 'candidates:[0-9]*' "$STATS" | cut -d: -f2)
    echo "sig=14 wall=${wall}s total_time=${tt} whole=${whole} incomplete=$((GT-whole)) unfit=${unfit} cand=${cand}"
    echo "昨日参考: sig=14 wall=1826.4s total_time=1782.71s whole=258789 incomplete=17"
  else
    echo "sig=14 TIMEOUT wall=${wall}s"
  fi
} > "$OUT"
echo "DONE $(date '+%T')" >> "$OUT"
