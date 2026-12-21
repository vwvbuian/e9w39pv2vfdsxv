#!/bin/bash
# ss_join_i_hd_cd_t_d (tpcds_3) 固定采样量：1e6/2e6/4e6/6e6/8e6
# 顺序：先 rep1 跑完 5 个采样量，再 rep2..5（便于尽快得到整表）
# 结果写入 pyro_compare/sampling/fixed_ss/
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
OUT=$BASE/fixed_ss
EXE=$PROJ/x64/Release/Project1.exe
LOG=$PROJ/_repeat_ss_fixed.log
NREP=${NREP:-5}
mkdir -p "$OUT"
: > "$LOG"

run_one() {
  local S=$1 L=$2 R=$3
  rm -f "$BASE/ss_join_i_hd_cd_t_d_stati_default.txt" "$BASE/ss_join_i_hd_cd_t_d_ours_default.json"
  local t0=$(date +%s)
  "$EXE" ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode "$S" > "$PROJ/_run_ss_${L}_${R}.log" 2>&1
  local rc=$?
  local t1=$(date +%s)
  if [ -f "$BASE/ss_join_i_hd_cd_t_d_stati_default.txt" ]; then
    mv -f "$BASE/ss_join_i_hd_cd_t_d_ours_default.json"  "$OUT/ss_join_i_hd_cd_t_d_ours_default_${L}_rep${R}.json"
    mv -f "$BASE/ss_join_i_hd_cd_t_d_stati_default.txt"  "$OUT/ss_join_i_hd_cd_t_d_stati_default_${L}_rep${R}.txt"
    echo "S=$L rep=$R rc=$rc wall=$((t1-t0))s $(grep -o 'agr_size:[0-9]*' $OUT/ss_join_i_hd_cd_t_d_stati_default_${L}_rep${R}.txt) $(grep -o 'sample_size:[0-9]*' $OUT/ss_join_i_hd_cd_t_d_stati_default_${L}_rep${R}.txt) $(grep -o 'whole:[0-9]* overfit:[0-9]* unfit:[0-9]*' $OUT/ss_join_i_hd_cd_t_d_stati_default_${L}_rep${R}.txt)" >> "$LOG"
  else
    echo "S=$L rep=$R FAIL rc=$rc wall=$((t1-t0))s" >> "$LOG"
  fi
}

for R in $(seq 1 $NREP); do
  for pair in "1000000 1e6" "2000000 2e6" "4000000 4e6" "6000000 6e6" "8000000 8e6"; do
    set -- $pair
    run_one "$1" "$2" "$R"
  done
  echo "=== rep $R done $(date '+%T') ===" >> "$LOG"
done
echo "ALL DONE" >> "$LOG"
