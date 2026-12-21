#!/bin/bash
# Project1 大表 5 次测试 (14/14, 自适应采样, 非并行)
# cc_join_ss, inv_join_w_i_d, ss_join_i_hd_cd_t_d
set -u
EXE=/mnt/d/project/Fd/Project1/x64/Release
ALPHA=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
OUT=/mnt/d/project/Fd/Project1/logs/big3_runs.log
mkdir -p /mnt/d/project/Fd/Project1/logs
: > "$OUT"

run5() {
  local ds=$1 inp=$2
  local sum_w=0 sum_sample=0 sum_miss=0 n=0
  for i in 1 2 3 4 5; do
    cd "$EXE"
    t0=$(date +%s.%N)
    cmd.exe /c "Project1.exe $ds $inp 0 0.01 14 14" > /dev/null 2>&1
    t1=$(date +%s.%N)
    wall=$(awk -v a=$t0 -v b=$t1 'BEGIN{printf "%.2f", b-a}')
    s="$ALPHA/${ds}_stati0.01_default.txt"
    whole=$(grep -o 'whole:[0-9]*' "$s" 2>/dev/null | cut -d: -f2)
    unfit=$(grep -o 'unfit:[0-9]*' "$s" 2>/dev/null | cut -d: -f2)
    sample=$(grep -o 'sample_size:[0-9]*' "$s" 2>/dev/null | cut -d: -f2)
    echo "$ds r$i: wall=${wall}s whole=${whole} unfit=${unfit} sample=${sample}" >> "$OUT"
    sum_w=$(awk -v a="$sum_w" -v b="$wall" 'BEGIN{print a+b}')
    sum_sample=$((sum_sample + ${sample:-0}))
    sum_miss=$((sum_miss + ${unfit:-0}))
    n=$((n+1))
  done
  echo "$ds 平均: wall=$(awk -v a="$sum_w" -v n="$n" 'BEGIN{printf "%.2f", a/n}')s 平均缺=$((sum_miss/n)) 平均采样=$((sum_sample/n))" >> "$OUT"
}
run5 cc_join_ss_full_dim cc_join_ss
run5 inv_join_w_i_d inv_join_w_i_d_encode
run5 ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode
echo "ALL DONE $(date '+%T')" >> "$OUT"
