#!/bin/bash
# Run sig13 (SIGNIFICANCE=13, UNKNOWN_BOUND=13) on diabetic_30c N times.
# Capture wall time, internal total_time, and whole/overfit/unfit per run.
set -u
N="${N:-5}"
STATS=/mnt/d/project/CudaRuntime1/pyro_compare/alpha/diabetic_30c_stati0.01_default.txt
OUTDIR=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
LOG=/mnt/d/project/Fd/Project1/logs/diab_sig13_runs.log
: > "$LOG"

echo "sig13 diabetic_30c x${N}  (golden whole=23453)" | tee -a "$LOG"
echo "----------------------------------------------" | tee -a "$LOG"

for r in $(seq 1 "$N"); do
  rm -f "$STATS"
  t0=$(date +%s.%N)
  cmd.exe /c "cd /d D:\\project\\Fd\\Project1\\x64\\Release && Project1.exe diabetic_30c diabetic_30c_encode > D:\\diab_sig13_$r.log 2>&1" \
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
    acc=$(awk -v w="$whole" 'BEGIN{printf "%.4f", w/23453}')
    cp "$STATS" "$OUTDIR/diabetic_30c_stati0.01_sig13_r$r.txt"
    echo "r$r  wall=${wall}s  total_time=${tt}s  whole=${whole}  overfit=${overfit}  unfit=${unfit}  acc=${acc}" | tee -a "$LOG"
  else
    echo "r$r  TIMEOUT  wall=${wall}s" | tee -a "$LOG"
  fi
done

echo "----------------------------------------------" | tee -a "$LOG"
# summary
awk '/^r[0-9]+ / {
  split($0,a," "); 
  # extract whole and wall
  for(i=1;i<=NF;i++){
    if($i ~ /^whole=/){w=substr($i,7)}
    if($i ~ /^wall=/){split($i,b,"="); t=b[2]}
    if($i ~ /^total_time=/){split($i,b,"="); tt=b[2]}
    if($i ~ /^acc=/){split($i,b,"="); ac=b[2]}
  }
  sum_t+=t; sum_tt+=tt; sum_w+=w; sum_ac+=ac; n++
}
END{
  printf "AVG wall=%.2fs  AVG total_time=%.3fs  AVG whole=%.1f  AVG acc=%.4f\n", sum_t/n, sum_tt/n, sum_w/n, sum_ac/n
}' "$LOG" | tee -a "$LOG"
