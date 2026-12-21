#!/bin/bash
# Run inv_join_w_i_d 10 times at alpha=0.01 (current build), compare vs golden.
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
A_DIR=$BASE/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$A_DIR/_logs12
mkdir -p "$LOGDIR"
DATA=inv_join_w_i_d; INP=inv_join_w_i_d_encode; A=0.01
REPS=${REPS:-10}
STATUS=$LOGDIR/rep10_${DATA}_${A}.log
: > "$STATUS"

cd "$EXE_DIR" || exit 1
cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1 </dev/null
sleep 1

for r in $(seq 1 "$REPS"); do
  js="$A_DIR/${DATA}_ours${A}_default.json"; st="$A_DIR/${DATA}_stati${A}_default.txt"
  rm -f "$js" "$st"
  echo "=== rep$r start $(date '+%T') ===" >> "$STATUS"
  t0=$(date +%s)
  ./Project1.exe "$DATA" "$INP" 0 "$A" > "$LOGDIR/rep10_${DATA}_r${r}.log" 2>&1 </dev/null &
  pid=$!
  el=0
  while :; do
    sleep 3; el=$((el+3))
    if [ -f "$st" ] && grep -q "whole:" "$st"; then break; fi
    if [ "$el" -ge 1200 ]; then break; fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1 </dev/null
  kill -9 "$pid" 2>/dev/null
  t1=$(date +%s); wall=$((t1-t0))
  if [ -s "$js" ]; then
    cp "$js" "$A_DIR/${DATA}_ours${A}_default_rep${r}.json"
    cp "$st" "$A_DIR/${DATA}_stati${A}_default_rep${r}.txt"
    fd=$(python3 -c "import json;print(sum(len(e.get('rhs',[])) for e in json.load(open('$js',encoding='utf-8'))))" 2>/dev/null)
    w=$(grep -o 'whole:[0-9]*' "$st" | tail -1)
    ov=$(grep -o 'overfit:[0-9]*' "$st" | tail -1)
    un=$(grep -o 'unfit:[0-9]*' "$st" | tail -1)
    tt=$(grep -o 'total_time:[0-9.]*' "$st" | head -1)
    ag=$(grep -o 'agr_size:[0-9]*' "$st" | head -1)
    echo "rep$r wall=${wall}s fd=$fd $w $ov $un $tt $ag" >> "$STATUS"
  else
    echo "rep$r FAIL wall=${wall}s" >> "$STATUS"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
