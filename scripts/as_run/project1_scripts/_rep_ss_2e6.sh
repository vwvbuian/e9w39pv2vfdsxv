#!/bin/bash
# Repeat ss_join_i_hd_cd_t_d: alpha=0.01, fixed n=2e6. Append as repN into sampling/fixed_ss/.
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
OUT=$BASE/sampling/fixed_ss
EXE_DIR=$PROJ/x64/Release
LOGDIR=$BASE/alpha/_logs
mkdir -p "$LOGDIR" "$OUT"
STATUS=$LOGDIR/ss_rep_status.log
: > "$STATUS"

NREP=${NREP:-5}
START=${START:-4}
TIMEOUT=${TIMEOUT:-3600}

cd "$EXE_DIR" || exit 1
for i in $(seq "$START" $((START+NREP-1))); do
  js="$BASE/alpha/ss_join_i_hd_cd_t_d_ours0.01_default.json"
  st="$BASE/alpha/ss_join_i_hd_cd_t_d_stati0.01_default.txt"
  rm -f "$js" "$st"
  echo "=== rep$i start $(date '+%T') ===" >> "$STATUS"
  t0=$(date +%s)
  ./Project1.exe ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode 2000000 0.01 > "$LOGDIR/ss_rep${i}.log" 2>&1 &
  pid=$!
  elapsed=0
  while :; do
    sleep 10; elapsed=$((elapsed+10))
    if [ -f "$st" ] && grep -q "whole:" "$st"; then break; fi
    if [ "$elapsed" -ge "$TIMEOUT" ]; then echo "rep$i TIMEOUT ${elapsed}s" >> "$STATUS"; break; fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" > /dev/null 2>&1
  kill -9 "$pid" 2>/dev/null
  wall=$(( $(date +%s) - t0 ))
  if [ -f "$st" ] && grep -q "whole:" "$st"; then
    mv -f "$js" "$OUT/ss_join_i_hd_cd_t_d_ours_default_2e6_rep${i}.json"
    mv -f "$st" "$OUT/ss_join_i_hd_cd_t_d_stati_default_2e6_rep${i}.txt"
    echo "rep$i DONE wall=${wall}s $(grep -o 'lower_bound_afd:[0-9]*' "$OUT/ss_join_i_hd_cd_t_d_stati_default_2e6_rep${i}.txt") $(grep -o 'whole:[0-9]* overfit:[0-9]* unfit:[0-9]*' "$OUT/ss_join_i_hd_cd_t_d_stati_default_2e6_rep${i}.txt")" >> "$STATUS"
  else
    echo "rep$i FAIL wall=${wall}s" >> "$STATUS"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
