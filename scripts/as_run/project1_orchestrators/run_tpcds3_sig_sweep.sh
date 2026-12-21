#!/bin/bash
# tpcds_3 (= ss_join_i_hd_cd_t_d, 97 cols x 1M rows) SIGNIFICANCE 0..15 sweep.
# UNKNOWN_BOUND=14, alpha=0.01, GT = ground_truth/ss_join_i_hd_cd_t_d_ours_default.json.
# 轮询 stats 出现 "whole:" 判定完成 -> 强制 taskkill 解决不退出问题.
set -u
EXE=/mnt/d/project/Fd/Project1/x64/Release
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
ALPHA=$BASE/alpha
GT_JSON=$BASE/ground_truth/ss_join_i_hd_cd_t_d_ours_default.json
STATS="$ALPHA/tpcds_3_stati0.01_default.txt"
# main.cpp 的 cmp_with_truly 按 data_file=tpcds_3 找 golden 文件 ground_truth/tpcds_3_ours.json，
# 实际 GT 在 ss_join_i_hd_cd_t_d_ours.json，启动前复制一份，否则比对阶段读不到 GT、whole 不写入。
GT_COPY=$BASE/ground_truth/tpcds_3_ours.json
if [ ! -f "$GT_COPY" ]; then
  cp "$BASE/ground_truth/ss_join_i_hd_cd_t_d_ours.json" "$GT_COPY"
  echo "GT 已复制: $GT_COPY"
fi
OUT=/mnt/d/project/Fd/Project1/logs/tpcds3_sig_sweep.log
PER_SIG_TIMEOUT="${PER_SIG_TIMEOUT:-3600}"   # 60 min/sig 兜底

GT=$(python3 -c "import json;d=json.load(open('$GT_JSON',encoding='utf-8'));print(sum(len(e.get('rhs',[])) for e in d))")
: > "$OUT"
echo "GT(单RHS)=$GT data=tpcds_3(=ss_join_i_hd_cd_t_d) cols=97 rows=1e6 ub=14 alpha=0.01" >> "$OUT"
for sig in $(seq 0 15); do
  rm -f "$STATS" "$ALPHA/tpcds_3_ours0.01_default.json"
  t0=$(date +%s.%N)
  cd "$EXE"
  cmd.exe /c "Project1.exe tpcds_3 ss_join_i_hd_cd_t_d_encode 0 0.01 14 $sig" > /dev/null 2>&1 &
  pid=$!
  ok=0
  el=0
  while [ "$el" -lt "$PER_SIG_TIMEOUT" ]; do
    if [ -f "$STATS" ] && grep -q 'whole:' "$STATS" 2>/dev/null; then ok=1; break; fi
    sleep 5; el=$((el+5))
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
  kill -9 "$pid" 2>/dev/null
  t1=$(date +%s.%N)
  wall=$(awk -v a=$t0 -v b=$t1 'BEGIN{printf "%.1f", b-a}')
  if [ "$ok" = "1" ]; then
    whole=$(grep -o 'whole:[0-9]*' "$STATS" | cut -d: -f2)
    unfit=$(grep -o 'unfit:[0-9]*' "$STATS" | cut -d: -f2)
    sample=$(grep -o 'sample_size:[0-9]*' "$STATS" | cut -d: -f2)
    tt=$(grep -o 'total_time:[0-9.]*' "$STATS" | cut -d: -f2)
    cand=$(grep -o 'candidates:[0-9]*' "$STATS" | cut -d: -f2)
    echo "sig=$sig wall=${wall}s total_time=${tt} whole=${whole} incomplete=$((GT-whole)) unfit=${unfit} sample=${sample} cand=${cand}" >> "$OUT"
  else
    echo "sig=$sig TIMEOUT wall=${wall}s" >> "$OUT"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$OUT"
