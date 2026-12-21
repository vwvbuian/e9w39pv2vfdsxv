#!/bin/bash
# Compare z-mult (reject side) x SIGNIFICANCE over repeated runs.
# combo format: "mult:sig"
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
A=$BASE/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$A/_logs
mkdir -p "$LOGDIR"
DATA=${DATA:-diabetic_30c}; INPUT=${INPUT:-diabetic_30c_encode}
N=${N:-2000000}; ALPHA=${ALPHA:-0.01}
COMBOS=${COMBOS:-"1:13 2.5:13 1:16 2.5:16"}
REPS=${REPS:-10}
GOLD=$A/${DATA}_ours${ALPHA}_default_exact.json
STATUS=$LOGDIR/zexp_${DATA}_${ALPHA}.log
: > "$STATUS"
cd "$EXE_DIR" || exit 1
for C in $COMBOS; do
  M=${C%%:*}; S=${C##*:}
  for R in $(seq 1 "$REPS"); do
    js="$A/${DATA}_ours${ALPHA}_default.json"; st="$A/${DATA}_stati${ALPHA}_default.txt"
    rm -f "$js" "$st"
    ./Project1.exe "$DATA" "$INPUT" "$N" "$ALPHA" "$M" "$S" > "$LOGDIR/zexp_${M}_${S}_r${R}.log" 2>&1 &
    pid=$!
    el=0
    while :; do
      sleep 4; el=$((el+4))
      if [ -f "$st" ] && grep -q "whole:" "$st"; then break; fi
      if [ "$el" -ge 1800 ]; then break; fi
    done
    cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1
    kill -9 "$pid" 2>/dev/null
    if [ -f "$st" ] && grep -q "whole:" "$st"; then
      inc=$(python3 "$BASE/compare_incomplete.py" "$GOLD" "$js" 2>/dev/null | tail -1 | awk -F'|' '{gsub(/ /,"",$5); print $5}')
      over=$(python3 "$BASE/compare_incomplete.py" "$GOLD" "$js" 2>/dev/null | tail -1 | awk -F'|' '{gsub(/ /,"",$7); print $7}')
      tt=$(grep -o 'total_time:[0-9.eE+-]*' "$st" | head -1 | cut -d: -f2)
      tv=$(grep -o 'to_calculate:[0-9]*' "$st" | head -1 | cut -d: -f2)
      au=$(grep -o '|auditor::[0-9.eE+-]*' "$st" | head -1 | cut -d: -f3)
      echo "$M $S $R inc=$inc over=$over to_validate=$tv auditor=$au total=$tt" >> "$STATUS"
    else
      echo "$M $S $R FAIL" >> "$STATUS"
    fi
  done
  echo "=== mult=$M sig=$S done $(date '+%T') ===" >> "$STATUS"
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
