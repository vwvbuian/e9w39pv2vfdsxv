#!/bin/bash
v=$1
cd /mnt/d/project/Fd/Project1 || exit 1
sed -i -E "s/cnt == [0-9.]+e6/cnt == ${v}e6/" sampler.h
cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" > /tmp/build_diag_${v}.log 2>&1
if ! grep -q "Project1.exe" /tmp/build_diag_${v}.log || grep -qi "error C\|error MSB" /tmp/build_diag_${v}.log; then
  echo "$v BUILD_FAIL"; exit 1
fi
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
rm -f "$SAMP/diabetic_30c_stati_default.txt"
cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\diag_run_${v}.log 2>&1"
if [ -f "$SAMP/diabetic_30c_stati_default.txt" ]; then
  mv -f "$SAMP/diabetic_30c_stati_default.txt" "$SAMP/diabetic_30c_stati_default_${v}e6.txt"
  cp -f "$SAMP/diabetic_30c_ours_default.json" "$SAMP/diabetic_30c_ours_default_${v}e6.json"
  agr=$(grep -o 'agr_size:[0-9]*' "$SAMP/diabetic_30c_stati_default_${v}e6.txt" | head -1 | cut -d: -f2)
  tt=$(grep -o 'total_time:[0-9.]*' "$SAMP/diabetic_30c_stati_default_${v}e6.txt" | head -1 | cut -d: -f2)
  echo "$v OK agr=$agr total=$tt"
else
  echo "$v NO_OUTPUT"
fi
