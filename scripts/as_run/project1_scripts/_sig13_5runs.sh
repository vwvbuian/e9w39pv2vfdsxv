#!/bin/bash
# Generic: run sig13 on <DATA> <INPUT> N times, capture time + whole.
# Usage: bash _sig13_5runs.sh <DATA> <INPUT> [N]
set -u
DATA="${1:?usage: _sig13_5runs.sh DATA INPUT [N]}"
INPUT="${2:?usage: _sig13_5runs.sh DATA INPUT [N]}"
N="${3:-5}"

STATS=/mnt/d/project/CudaRuntime1/pyro_compare/alpha/${DATA}_stati0.01_default.txt
OUTDIR=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
LOG=/mnt/d/project/Fd/Project1/logs/${DATA}_sig13_runs.log
: > "$LOG"

echo "sig13 ${DATA} x${N}" | tee -a "$LOG"
echo "----------------------------------------------" | tee -a "$LOG"

for r in $(seq 1 "$N"); do
  rm -f "$STATS"
  t0=$(date +%s.%N)
  cmd.exe /c "cd /d D:\\project\\Fd\\Project1\\x64\\Release && Project1.exe ${DATA} ${INPUT} > D:\\${DATA}_sig13_$r.log 2>&1" \
    < /dev/null > /dev/null 2>&1 &
  cpid=$!
  ok=0
  for i in $(seq 1 900); do
    if [ -f "$STATS" ] && grep -q 'whole:' "$STATS" 2>/dev/null; then ok=1; break; fi
    sleep 2
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
  kill -9 "$cpid" 2>/dev/null
  t1=$(date +%s.%N)
  wall=$(awk -v a="$t0" -v b="$t1" 'BEGIN{printf "%.2f", b-a}')
  if [ "$ok" = "1" ]; then
    whole=$(grep -o 'whole:[0-9]*' "$STATS" | head -1 | cut -d: -f2)
    overfit=$(grep -o 'overfit:[0-9]*' "$STATS" | head -1 | cut -d: -f2)
    unfit=$(grep -o 'unfit:[0-9]*' "$STATS" | head -1 | cut -d: -f2)
    tt=$(grep -o 'total_time:[0-9.]*' "$STATS" | head -1 | cut -d: -f2)
    cp "$STATS" "$OUTDIR/${DATA}_stati0.01_sig13_r$r.txt"
    echo "r$r  wall=${wall}s  total_time=${tt}s  whole=${whole}  overfit=${overfit}  unfit=${unfit}" | tee -a "$LOG"
  else
    echo "r$r  TIMEOUT  wall=${wall}s" | tee -a "$LOG"
  fi
done

echo "----------------------------------------------" | tee -a "$LOG"
awk '/^r[0-9]+ / {
  for(i=1;i<=NF;i++){
    if($i ~ /^wall=/){split($i,b,"="); t+=b[2]}
    if($i ~ /^total_time=/){split($i,b,"="); tt+=b[2]}
    if($i ~ /^whole=/){w+=substr($i,7)}
  }
  n++
}
END{ printf "AVG wall=%.2fs  AVG total_time=%.3fs  AVG whole=%.1f\n", t/n, tt/n, w/n }' "$LOG" | tee -a "$LOG"
