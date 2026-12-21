#!/bin/bash
# 固定采样量 diabetic_30c 实验：4e6/8e6/16e6/32e6/64e6，每个跑 5 次
# 结果写入 pyro_compare/sampling/fixed_diabetic/
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
OUT=$BASE/fixed_diabetic
EXE=$PROJ/x64/Release/Project1.exe
LOG=$PROJ/_repeat_diabetic_fixed.log
mkdir -p "$OUT"
: > "$LOG"

for S in 4000000 8000000 16000000 32000000 64000000; do
  case $S in
    4000000) L=4e6;; 8000000) L=8e6;; 16000000) L=16e6;; 32000000) L=32e6;; 64000000) L=64e6;;
  esac
  for R in 1 2 3 4 5; do
    rm -f "$BASE/diabetic_30c_stati_default.txt" "$BASE/diabetic_30c_ours_default.json"
    t0=$(date +%s)
    "$EXE" diabetic_30c diabetic_30c_encode "$S" > "$PROJ/_run_diabetic_${L}_${R}.log" 2>&1
    rc=$?
    t1=$(date +%s)
    if [ -f "$BASE/diabetic_30c_stati_default.txt" ]; then
      mv -f "$BASE/diabetic_30c_ours_default.json"  "$OUT/diabetic_30c_ours_default_${L}_rep${R}.json"
      mv -f "$BASE/diabetic_30c_stati_default.txt"  "$OUT/diabetic_30c_stati_default_${L}_rep${R}.txt"
      echo "S=$L rep=$R rc=$rc wall=$((t1-t0))s $(grep -o 'agr_size:[0-9]*' $OUT/diabetic_30c_stati_default_${L}_rep${R}.txt) $(grep -o 'sample_size:[0-9]*' $OUT/diabetic_30c_stati_default_${L}_rep${R}.txt) $(grep -o 'whole:[0-9]* overfit:[0-9]* unfit:[0-9]*' $OUT/diabetic_30c_stati_default_${L}_rep${R}.txt)" >> "$LOG"
    else
      echo "S=$L rep=$R FAIL rc=$rc" >> "$LOG"
    fi
  done
done
echo "ALL DONE" >> "$LOG"
cat "$LOG"
