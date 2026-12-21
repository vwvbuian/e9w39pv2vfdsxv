#!/bin/bash
# Repeated runs per rejection-side z multiplier, then mean incomplete.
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
REPS=${REPS:-5}
GOLD=$A/${DATA}_ours${ALPHA}_default_exact.json
STATUS=$LOGDIR/zreps_${DATA}_${ALPHA}_status.log
: > "$STATUS"
cd "$EXE_DIR" || exit 1
for M in $MULTS; do
  for R in $(seq 1 "$REPS"); do
    js="$A/${DATA}_ours${ALPHA}_default.json"; st="$A/${DATA}_stati${ALPHA}_default.txt"
    rm -f "$js" "$st"
    ./Project1.exe "$DATA" "$INPUT" "$N" "$ALPHA" "$M" > "$LOGDIR/zrep_${DATA}_${ALPHA}_z${M}_r${R}.log" 2>&1 &
    pid=$!
    el=0
    while :; do
      sleep 4; el=$((el+4))
      if [ -f "$st" ] && grep -q "whole:" "$st"; then break; fi
      if [ "$el" -ge 1800 ]; then echo "z=$M r=$R TIMEOUT" >> "$STATUS"; break; fi
    done
    cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
    kill -9 "$pid" 2>/dev/null
    if [ -f "$st" ]; then
      cp -f "$js" "$A/${DATA}_ours${ALPHA}_zmult${M}_rep${R}.json"
      cp -f "$st" "$A/${DATA}_stati${ALPHA}_zmult${M}_rep${R}.txt"
      inc=$(python3 "$BASE/compare_incomplete.py" "$GOLD" "$js" 2>/dev/null | tail -1 | awk -F'|' '{gsub(/ /,"",$5); print $5}')
      tt=$(grep -o 'total_time:[0-9.eE+-]*' "$st" | head -1 | cut -d: -f2)
      tv=$(grep -o 'to_calculate:[0-9]*' "$st" | head -1 | cut -d: -f2)
      au=$(grep -o '|auditor::[0-9.eE+-]*' "$st" | head -1 | cut -d: -f3)
      echo "$M $R inc=$inc to_validate=$tv auditor=$au total=$tt" >> "$STATUS"
    else
      echo "$M $R FAIL" >> "$STATUS"
    fi
  done
  echo "=== z=$M done $(date '+%T') ===" >> "$STATUS"
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
