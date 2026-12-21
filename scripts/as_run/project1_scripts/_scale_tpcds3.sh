#!/bin/bash
# tpcds_3 (ss_join_i_hd_cd_t_d) row/column scalability sweep.
# For each pct: column subset (cols=round(97*pct/100), rows=1e6) then row subset (cols=97, rows=pct*10000).
# Workflow per point: sed the two numbers in PreProcessor.h -> rebuild -> run -> collect.
# Usage: PCTS="10 20 30" bash _scale_tpcds3.sh
PROJ=/mnt/d/project/Fd/Project1
BASE=/mnt/d/project/CudaRuntime1/pyro_compare
ALPHA=$BASE/alpha
OUT=$BASE/scaling/tpcds3
EXE_DIR=$PROJ/x64/Release
LOGDIR=$OUT/_logs
mkdir -p "$OUT" "$LOGDIR"
STATUS=$LOGDIR/status.log
DATA=ss_join_i_hd_cd_t_d_encode
PCTS="${PCTS:-10 20 30 40 50 60 70 80 90 100}"
TOTAL_ROWS=1000000
TOTAL_COLS=97

set_nums() {
  sed -i -E "s/rel\.rec_size = [0-9]+;/rel.rec_size = $2;/" "$PROJ/PreProcessor.h"
  sed -i -E "s/rel\.pad_attri_size = rel\.attri_size = [0-9]+;/rel.pad_attri_size = rel.attri_size = $1;/" "$PROJ/PreProcessor.h"
}

build() {
  timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > "$LOGDIR/build.log" 2>&1
  grep -q "Project1.vcxproj ->" "$LOGDIR/build.log"
}

run_one() { # $1 tag  $2 cols  $3 rows
  local tag=$1 cols=$2 rows=$3
  local js="$ALPHA/${tag}_ours0.01_default.json" st="$ALPHA/${tag}_stati0.01_default.txt"
  rm -f "$js" "$st"
  cd "$EXE_DIR" || exit 1
  local t0=$(date +%s)
  ./Project1.exe "$tag" "$DATA" 0 0.01 > "$LOGDIR/${tag}.log" 2>&1 < /dev/null &
  local pid=$!
  for i in $(seq 1 3600); do
    sleep 2
    if [ -f "$st" ] && grep -q "total_time" "$st" && [ -s "$js" ]; then break; fi
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" >/dev/null 2>&1 </dev/null
  kill -9 "$pid" 2>/dev/null
  local t1=$(date +%s); local wall=$((t1-t0))
  if [ -s "$js" ] && grep -q "total_time" "$st"; then
    cp "$js" "$OUT/${tag}.json"; cp "$st" "$OUT/${tag}.txt"
    local fd=$(python3 -c "import json,sys;d=json.load(open(sys.argv[1],encoding='utf-8'));print(sum(len(e.get('rhs',[])) for e in d))" "$js" 2>/dev/null)
    local tt=$(grep -o 'total_time:[0-9.]*' "$st" | head -1 | cut -d: -f2)
    local ag=$(grep -o 'agr_size:[0-9]*' "$st" | head -1 | cut -d: -f2)
    local ca=$(grep -o 'candidates:[0-9]*' "$st" | head -1 | cut -d: -f2)
    echo "$tag cols=$cols rows=$rows wall=${wall}s fd=$fd agr=$ag cand=$ca total=${tt}" >> "$STATUS"
  else
    echo "$tag cols=$cols rows=$rows FAIL wall=${wall}s" >> "$STATUS"
  fi
}

for p in $PCTS; do
  nc=$(awk -v c=$TOTAL_COLS -v p=$p 'BEGIN{printf "%d", int(c*p/100+0.5)}')
  set_nums "$nc" "$TOTAL_ROWS"
  if build; then run_one "ss_c${p}" "$nc" "$TOTAL_ROWS"; else echo "ss_c${p} BUILD_FAIL" >> "$STATUS"; fi

  nr=$(awk -v r=$TOTAL_ROWS -v p=$p 'BEGIN{printf "%d", int(r*p/100+0.5)}')
  set_nums "$TOTAL_COLS" "$nr"
  if build; then run_one "ss_r${p}" "$TOTAL_COLS" "$nr"; else echo "ss_r${p} BUILD_FAIL" >> "$STATUS"; fi
  echo "=== pct=$p done $(date '+%T') ===" >> "$STATUS"
done
echo "ALL DONE $(date '+%T')" >> "$STATUS"
