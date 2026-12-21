#!/bin/bash
PROJ=/mnt/d/project/Fd/Project1
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
LOG=$PROJ/_sweep_diag.log
: > "$LOG"
for v in "$@"; do
  cd "$PROJ"
  sed -i -E "s/cnt == [0-9.]+e6/cnt == ${v}e6/" sampler.h
  grep -q "cnt == ${v}e6" sampler.h || { echo "$v SED_FAIL" >> "$LOG"; continue; }
  timeout 1200 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > /tmp/build_diag_${v}.log 2>&1
  if ! grep -q "Project1.vcxproj ->" /tmp/build_diag_${v}.log; then echo "$v BUILD_FAIL" >> "$LOG"; continue; fi
  rm -f "$SAMP/diabetic_30c_stati_default.txt" "$SAMP/diabetic_30c_ours_default.json"
  timeout 7200 cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\diag_run_${v}.log 2>&1" < /dev/null
  if [ -f "$SAMP/diabetic_30c_stati_default.txt" ]; then
    mv -f "$SAMP/diabetic_30c_stati_default.txt" "$SAMP/diabetic_30c_stati_default_${v}e6.txt"
    cp -f "$SAMP/diabetic_30c_ours_default.json" "$SAMP/diabetic_30c_ours_default_${v}e6.json"
    echo "$v OK $(grep -o 'total_time:[0-9.]*' "$SAMP/diabetic_30c_stati_default_${v}e6.txt") $(date '+%T')" >> "$LOG"
  else
    echo "$v NO_OUTPUT $(date '+%T')" >> "$LOG"
  fi
done
echo "ALL DONE $(date '+%T')" >> "$LOG"
