#!/bin/bash
# pyro 行列扩展: 每点 timeout 2000s, 超时则中止该曲线后续更大点
PYRO=/mnt/d/download/pyro-master/pyro-cpp/pyro
BASE=/mnt/d/download/pyro_run
SCALE=/mnt/d/project/CudaRuntime1/pyro_compare/scaling
LOG=/mnt/d/project/Fd/Project1/logs/pyro_scaling.log
CSV=$SCALE/results_pyro.csv
TIMEOUT=2000
run_curve() {
  local curve=$1; shift
  for name in "$@"; do
    local csv=""
    [ "$curve" = "col" ] && csv="$BASE/col_scaling/$name.csv"
    [ "$curve" = "row" ] && csv="$BASE/row_scaling/$name.csv"
    echo "== pyro $curve $name start $(date '+%T') ==" >> "$LOG"
    local t0=$(date +%s)
    timeout "$TIMEOUT" "$PYRO" --input "$csv" --max-fd-error 0.01 --no-keys --no-header --seed 1 > /tmp/pyro_$name.out 2>&1
    local rc=$?
    local t1=$(date +%s); local wall=$((t1-t0))
    if [ "$rc" = "124" ]; then
      echo "== pyro $curve $name TIMEOUT(${TIMEOUT}s) wall=${wall}s -> ABORT_CURVE ==" >> "$LOG"
      echo "$curve,$name,TIMEOUT,${wall}" >> "$CSV"
      return 1
    else
      local afd=$(grep -c 'AFD:' /tmp/pyro_$name.out)
      echo "== pyro $curve $name DONE wall=${wall}s afd=$afd ==" >> "$LOG"
      echo "$curve,$name,$afd,${wall}" >> "$CSV"
      cp /tmp/pyro_$name.out "$SCALE/${curve}/pyro_${name}.out" 2>/dev/null
    fi
  done
  return 0
}
echo "axis,name,afd,wall" > "$CSV"
run_curve col nc_20 nc_25 nc_30 nc_35 nc_40 nc_45 nc_50 nc_55 nc_60 nc_65
run_curve col col_20 col_25 col_30 col_35 col_40 col_45 col_50 col_55 col_60 col_65 col_70 col_75 col_80 col_85 col_90 col_95 col_100
run_curve row nc_col_50_row100000 nc_col_50_row200000 nc_col_50_row300000 nc_col_50_row400000 nc_col_50_row500000 nc_col_50_row600000 nc_col_50_row700000 nc_col_50_row800000 nc_col_50_row900000 nc_col_50_row1000000
run_curve row ss_col80row_100000 ss_col80row_200000 ss_col80row_300000 ss_col80row_400000 ss_col80row_500000 ss_col80row_600000 ss_col80row_700000 ss_col80row_800000 ss_col80row_900000 ss_col80row_1000000
echo "== pyro ALL DONE $(date '+%T') ==" >> "$LOG"
