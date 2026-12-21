#!/bin/bash
# Exact distinct agree-set counts (FullSampler parallel) for the SUB-1M-row datasets.
#
# Two hard-earned lessons baked in here:
#  1) MEMORY: the old __sample_block_parallel kept one full agree-set set PER THREAD
#     (T=24), so peak RAM ~ 24 x #distinct -> 32GB+swap thrash -> machine freeze.
#     The exe now merges thread-local buffers into one shared set periodically, and
#     caps RSS with an in-process watchdog. T defaults to 8.
#  2) WSL INTEROP: running ./Project1.exe directly sometimes never returns (the exe
#     has finished but /init hangs) AND swallows the exe's buffered stdout.
#     So we launch through cmd.exe with WINDOWS-side redirection, poll the log for
#     the result, then taskkill. This is the same pattern as _repeat_1e5.sh.
#
# Usage:
#   bash _fullagr_all.sh                       # default list below, T=8
#   T=12 MAXGB=24 bash _fullagr_all.sh
#   bash _fullagr_all.sh adult_encode spots_encode   # only these
set -u
OUT=/mnt/d/project/CudaRuntime1/pyro_compare/full_agree_sets
WINOUT='D:\project\CudaRuntime1\pyro_compare\full_agree_sets'
mkdir -p "$OUT"
STATUS=$OUT/fullagr_status.log
: >> "$STATUS"

T=${T:-8}
MAXGB=${MAXGB:-20}
MAXPAIRS=${MAXPAIRS:-0}
TIMEOUT=${TIMEOUT:-7200}          # seconds per dataset

# Only datasets with < 1,000,000 rows (>=1M are too big/slow for full pairs).
DEFAULT_LIST="adult_encode diabetic_30c_encode atom_encode fd-reduced-30 struct_sheet_range_encode spots_encode"
if [ "$#" -gt 0 ]; then LIST="$*"; else LIST="$DEFAULT_LIST"; fi

echo "=== RUN START $(date '+%F %T') threads=$T maxgb=$MAXGB maxpairs=$MAXPAIRS timeout=${TIMEOUT}s list=[$LIST] ===" >> "$STATUS"

for inp in $LIST; do
  LOG="$OUT/${inp}.log"
  if [ -s "$LOG" ] && grep -q "DISTINCT_AGREE_SETS" "$LOG" 2>/dev/null; then
    echo "=== $inp SKIP (already done) ===" >> "$STATUS"
    continue
  fi
  rm -f "$LOG"
  echo "=== $inp start $(date '+%T') threads=$T ===" >> "$STATUS"
  t0=$(date +%s)

  # Launch on the Windows side; redirection happens in cmd.exe so the interop layer
  # cannot swallow buffered stdout. Backgrounded because cmd.exe may not return.
  cmd.exe /c "cd /d D:\\project\\Fd\\Project1\\x64\\Release && Project1.exe fullagr $inp $T $MAXGB $MAXPAIRS > ${WINOUT}\\${inp}.log 2>&1" \
    < /dev/null > /dev/null 2>&1 &
  cpid=$!

  doneflag=0
  deadline=$((t0 + TIMEOUT))
  while true; do
    if grep -q "DISTINCT_AGREE_SETS" "$LOG" 2>/dev/null; then doneflag=1; break; fi
    if [ "$(date +%s)" -ge "$deadline" ]; then break; fi
    sleep 3
  done

  if [ "$doneflag" != "1" ]; then
    echo "$inp TIMEOUT after $(( $(date +%s) - t0 ))s -> killing" >> "$STATUS"
  fi
  cmd.exe /c "taskkill /F /IM Project1.exe" < /dev/null >/dev/null 2>&1
  kill -9 "$cpid" >/dev/null 2>&1
  t1=$(date +%s)

  if grep -q "DISTINCT_AGREE_SETS" "$LOG" 2>/dev/null; then
    echo "$inp WALL=$((t1-t0))s" >> "$STATUS"
    grep -E "PREPROCESS_S|DISTINCT_AGREE_SETS|PAIRS=|PAIRS_PER_S|SAMPLE_S|THREADS=|PEAK_RSS_MB|ABORTED" "$LOG" >> "$STATUS"
    grep -E "\[fullagr\]|aborting" "$LOG" | tail -5 >> "$STATUS"
  else
    echo "$inp NO-RESULT (see $LOG)" >> "$STATUS"
    [ -s "$LOG" ] && tail -3 "$LOG" >> "$STATUS"
  fi
done

echo "ALL DONE $(date '+%F %T')" >> "$STATUS"
