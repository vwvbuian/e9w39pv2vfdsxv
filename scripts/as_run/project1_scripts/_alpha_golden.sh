#!/bin/bash
# Generate exact golden per alpha (TEST/srel, full agree-set) for diabetic_30c.
PROJ=/mnt/d/project/Fd/Project1
ALPHA=/mnt/d/project/CudaRuntime1/pyro_compare/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$ALPHA/_logs
mkdir -p "$LOGDIR"
STATUS=$LOGDIR/golden_status.log
: > "$STATUS"

ALPHAS="${ALPHAS:-0.001 0.0005 0.0001 0.00005 0.00001 0.000005 0.000001}"
PER_ALPHA_TIMEOUT="${PER_ALPHA_TIMEOUT:-1200}"

cd "$EXE_DIR" || exit 1
for a in $ALPHAS; do
  stats="$ALPHA/diabetic_30c_stati${a}_default_exact.txt"
  rm -f "$ALPHA/diabetic_30c_ours${a}_default_exact.json" "$stats"
  echo "=== golden alpha=$a start $(date '+%T') ===" >> "$STATUS"
  t0=$(date +%s)
  ./Project1.exe diabetic_30c diabetic_30c_encode 0 "$a" exact > "$LOGDIR/golden_${a}.log" 2>&1 &
  pid=$!
  elapsed=0
  while :; do
    sleep 5
    elapsed=$((elapsed + 5))
    if [ -f "$stats" ] && grep -q "total_time" "$stats"; then break; fi
    if [ "$elapsed" -ge "$PER_ALPHA_TIMEOUT" ]; then
      echo "alpha=$a GOLDEN-TIMEOUT ${elapsed}s" >> "$STATUS"; break
    fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" > /dev/null 2>&1
  kill -9 "$pid" 2>/dev/null
  t1=$(date +%s); wall=$((t1 - t0))
  if [ -f "$stats" ] && grep -q "total_time" "$stats"; then
    echo "alpha=$a GOLDEN-OK wall=${wall}s $(grep -o 'lower_bound_afd:[0-9]*' "$stats") $(grep -o 'total_time:[0-9.]*' "$stats")" >> "$STATUS"
  else
    echo "alpha=$a GOLDEN-FAIL wall=${wall}s" >> "$STATUS"
  fi
done
echo "ALL GOLDEN DONE $(date '+%T')" >> "$STATUS"
