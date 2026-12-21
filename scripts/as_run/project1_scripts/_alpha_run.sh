#!/bin/bash
# Clean per-alpha timed runs for Hyper-AFD on diabetic_30c.
# Each alpha = own process. Completion detected via stats file containing "whole:".
# No external memory polling; internal total_time stays clean.
# LARGE alpha first. No memory-kill (per user). Long backstop timeout only.
PROJ=/mnt/d/project/Fd/Project1
ALPHA=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$ALPHA/_logs
mkdir -p "$LOGDIR"
STATUS=$LOGDIR/alpha_run_status.log
: > "$STATUS"

ALPHAS="${ALPHAS:-0.0005 0.0001 0.00005 0.00001 0.000005 0.000001}"
PER_ALPHA_TIMEOUT="${PER_ALPHA_TIMEOUT:-14400}"   # 4h backstop

cd "$EXE_DIR" || exit 1
for a in $ALPHAS; do
  stats="$ALPHA/diabetic_30c_stati${a}_default.txt"
  json="$ALPHA/diabetic_30c_ours${a}_default.json"
  rm -f "$stats" "$json"
  log="$LOGDIR/run_${a}.log"
  echo "=== alpha=$a start $(date '+%T') ===" >> "$STATUS"
  t0=$(date +%s)
  ./Project1.exe diabetic_30c diabetic_30c_encode 0 "$a" > "$log" 2>&1 &
  pid=$!
  elapsed=0
  done_flag=0
  while :; do
    sleep 5
    elapsed=$((elapsed + 5))
    if [ -f "$stats" ] && grep -q "whole:" "$stats"; then
      done_flag=1
      break
    fi
    if [ "$elapsed" -ge "$PER_ALPHA_TIMEOUT" ]; then
      echo "alpha=$a TIMEOUT after ${elapsed}s" >> "$STATUS"
      break
    fi
  done
  # stop the run + clean the lingering interop relay
  cmd.exe /c "taskkill /F /IM Project1.exe" > /dev/null 2>&1
  kill -9 "$pid" 2>/dev/null
  t1=$(date +%s); wall=$((t1 - t0))
  if [ "$done_flag" = "1" ]; then
    echo "alpha=$a DONE wall=${wall}s $(grep -o 'total_time:[0-9.]*' "$stats" | head -1)" >> "$STATUS"
  else
    echo "alpha=$a FAIL wall=${wall}s (last: $(tail -1 "$log" 2>/dev/null))" >> "$STATUS"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
