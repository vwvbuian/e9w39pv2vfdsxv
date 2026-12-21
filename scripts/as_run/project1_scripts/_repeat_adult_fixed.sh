#!/bin/bash
# 固定采样量 adult 实验：1e6/2e6/4e6/8e6，每个跑 5 次
# 结果写入 pyro_compare/sampling/fixed_adult/
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
OUT=$BASE/fixed_adult
EXE=$PROJ/x64/Release/Project1.exe
LOG=$PROJ/_repeat_adult_fixed.log
mkdir -p "$OUT"
: > "$LOG"

for S in 1000000 2000000 4000000 8000000; do
  case $S in
    1000000) L=1e6;; 2000000) L=2e6;; 4000000) L=4e6;; 8000000) L=8e6;;
  esac
  for R in 1 2 3 4 5; do
    rm -f "$BASE/adult_stati_default.txt" "$BASE/adult_ours_default.json"
    t0=$(date +%s.%N)
    "$EXE" adult adult_encode "$S" > "$PROJ/_run_adult_${L}_${R}.log" 2>&1
    rc=$?
    t1=$(date +%s.%N)
    if [ -f "$BASE/adult_stati_default.txt" ]; then
      mv -f "$BASE/adult_ours_default.json"  "$OUT/adult_ours_default_${L}_rep${R}.json"
      mv -f "$BASE/adult_stati_default.txt"  "$OUT/adult_stati_default_${L}_rep${R}.txt"
      echo "S=$L rep=$R rc=$rc wall=$(echo "$t1 - $t0" | bc) $(grep -o 'agr_size:[0-9]*' $OUT/adult_stati_default_${L}_rep${R}.txt) $(grep -o 'sample_size:[0-9]*' $OUT/adult_stati_default_${L}_rep${R}.txt) $(grep -o 'whole:[0-9]* overfit:[0-9]* unfit:[0-9]*' $OUT/adult_stati_default_${L}_rep${R}.txt)" >> "$LOG"
    else
      echo "S=$L rep=$R FAIL rc=$rc" >> "$LOG"
    fi
  done
done
echo "ALL DONE" >> "$LOG"
cat "$LOG"
