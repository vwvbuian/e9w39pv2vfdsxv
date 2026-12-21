#!/bin/bash
# Sweep rejection-side z multiplier for diabetic_30c, fixed n, given alpha.
# Usage: DATA=diabetic_30c INPUT=diabetic_30c_encode N=2000000 ALPHA=0.01 MULTS="1 2.5 4 8" bash _zmult_sweep.sh
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
A=$BASE/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$A/_logs
mkdir -p "$LOGDIR"

DATA=${DATA:-diabetic_30c}
INPUT=${INPUT:-diabetic_30c_encode}
N=${N:-2000000}
ALPHA=${ALPHA:-0.01}
MULTS=${MULTS:-"1 2.5 4 8"}
GOLD=$A/${DATA}_ours${ALPHA}_default_exact.json
TIMEOUT=${TIMEOUT:-1800}

cd "$EXE_DIR" || exit 1
for M in $MULTS; do
  js="$A/${DATA}_ours${ALPHA}_default.json"
  st="$A/${DATA}_stati${ALPHA}_default.txt"
  rm -f "$js" "$st"
  ./Project1.exe "$DATA" "$INPUT" "$N" "$ALPHA" "$M" > "$LOGDIR/zsweep_${DATA}_${ALPHA}_z${M}.log" 2>&1 &
  pid=$!
  el=0
  while :; do
    sleep 5; el=$((el+5))
    if [ -f "$st" ] && grep -q "whole:" "$st"; then break; fi
    if [ "$el" -ge "$TIMEOUT" ]; then echo "z=$M TIMEOUT" ; break; fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
  kill -9 "$pid" 2>/dev/null
  if [ -f "$st" ]; then
    mv -f "$js" "$A/${DATA}_ours${ALPHA}_default_zmult${M}.json" 2>/dev/null
    mv -f "$st" "$A/${DATA}_stati${ALPHA}_default_zmult${M}.txt" 2>/dev/null
    tv=$(grep -o 'to_calculate:[0-9]*' "$A/${DATA}_stati${ALPHA}_default_zmult${M}.txt" | head -1)
    au=$(grep -o '|auditor::[0-9.eE+-]*' "$A/${DATA}_stati${ALPHA}_default_zmult${M}.txt" | head -1)
    rf=$(grep -o '|refiner::[0-9.eE+-]*' "$A/${DATA}_stati${ALPHA}_default_zmult${M}.txt" | head -1)
    tt=$(grep -o 'total_time:[0-9.eE+-]*' "$A/${DATA}_stati${ALPHA}_default_zmult${M}.txt" | head -1)
    inc=$(python3 "$BASE/compare_incomplete.py" "$GOLD" "$A/${DATA}_ours${ALPHA}_default_zmult${M}.json" 2>/dev/null | tail -1 | awk -F'|' '{gsub(/ /,"",$5); print $5}')
    echo "alpha=$ALPHA z_mult=$M  $tv  $au  $rf  $tt  incomplete=$inc"
  else
    echo "alpha=$ALPHA z_mult=$M  FAIL (no stats)"
  fi
done
