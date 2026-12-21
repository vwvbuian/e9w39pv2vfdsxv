#!/bin/bash
# 扫 SIGNIFICANCE 0..15 (UNKNOWN_BOUND=14) 在 ss_join 上
# 轮询 stats 出现 "whole:" 判定完成 -> 强制 taskkill 解决不退出问题
set -u
EXE=/mnt/d/project/Fd/Project1/x64/Release
ALPHA=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
STATS="$ALPHA/ss_join_i_hd_cd_t_d_stati0.01_default.txt"
OUT=/mnt/d/project/Fd/Project1/logs/sig_sweep.log
PER_SIG_TIMEOUT="${PER_SIG_TIMEOUT:-2400}"   # 40 min/sig 兜底
: > "$OUT"
for sig in $(seq 0 15); do
  rm -f "$STATS"
  t0=$(date +%s.%N)
  cd "$EXE"
  cmd.exe /c "Project1.exe ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode 0 0.01 14 $sig" > /dev/null 2>&1 &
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
    echo "sig=$sig wall=${wall}s total_time=${tt} whole=${whole} incomplete=$((258806-whole)) unfit=${unfit} sample=${sample}" >> "$OUT"
  else
    echo "sig=$sig TIMEOUT wall=${wall}s" >> "$OUT"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$OUT"
