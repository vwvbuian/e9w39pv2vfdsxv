#!/bin/bash
# Run Hyper-AFD on the benchmark datasets at alpha=0.01 (default/paper config).
# Outputs go to pyro_compare/alpha/ as <name>_ours0.01_default.json / <name>_stati0.01_default.txt
# Usage: bash _run_alpha001_12.sh [group]
#   group = nonjoin (default) | join | all
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
ALPHA_DIR=$BASE/alpha
EXE_DIR=$PROJ/x64/Release
LOGDIR=$ALPHA_DIR/_logs12
mkdir -p "$LOGDIR"
GROUP="${1:-nonjoin}"
STATUS=$LOGDIR/run12_${GROUP}_status.log
: > "$STATUS"
A=0.01

NONJOIN="adult:adult_encode
diabetic_30c:diabetic_30c_encode
atom:atom_encode
fd-reduced-30:fd-reduced-30
struct_sheet_range:struct_sheet_range_encode
store_sales:store_sales_encode
ditag_feature:ditag_feature_encode
ncvoter1024000:ncvoter1024000_encode
spots:spots_encode"

JOIN="inv_join_w_i_d:inv_join_w_i_d_encode
cc_join_ss:cc_join_ss
ss_join_i_hd_cd_t_d:ss_join_i_hd_cd_t_d_encode"

case "$GROUP" in
  join) LIST="$JOIN" ;;
  all)  LIST="$NONJOIN
$JOIN" ;;
  *)    LIST="$NONJOIN" ;;
esac

cd "$EXE_DIR" || exit 1
cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1 </dev/null
sleep 1

while IFS=: read -r name inp; do
  [ -z "$name" ] && continue
  js="$ALPHA_DIR/${name}_ours${A}_default.json"
  st="$ALPHA_DIR/${name}_stati${A}_default.txt"
  rm -f "$js" "$st"
  log="$LOGDIR/run_${name}.log"
  echo "=== $name start $(date '+%T') ===" >> "$STATUS"
  t0=$(date +%s)
  ./Project1.exe "$name" "$inp" 0 "$A" > "$log" 2>&1 < /dev/null &
  pid=$!
  el=0
  while :; do
    sleep 3; el=$((el+3))
    if [ -f "$st" ] && grep -q "total_time" "$st" && [ -s "$js" ]; then break; fi
    if [ "$el" -ge 7200 ]; then break; fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1 </dev/null
  kill -9 "$pid" 2>/dev/null
  t1=$(date +%s); wall=$((t1-t0))
  if [ -s "$js" ]; then
    nfd=$(python3 -c "import json,sys;d=json.load(open(sys.argv[1],encoding='utf-8'));print(sum(len(e.get('rhs',[])) for e in d))" "$js" 2>/dev/null)
    echo "$name DONE wall=${wall}s fdpairs=$nfd $(grep -o 'total_time:[0-9.]*' "$st" | head -1) $(grep -o 'agr_size:[0-9]*' "$st" | head -1) $(grep -o 'candidates:[0-9]*' "$st" | head -1) $(grep -o 'lower_bound_afd:[0-9]*' "$st" | head -1)" >> "$STATUS"
  else
    echo "$name FAIL wall=${wall}s" >> "$STATUS"
  fi
done <<< "$LIST"
echo "ALL DONE $(date '+%T')" >> "$STATUS"
