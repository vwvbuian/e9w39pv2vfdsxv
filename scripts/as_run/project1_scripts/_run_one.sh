#!/bin/bash
data=$1
v=$2
cd /mnt/d/project/Fd/Project1 || exit 1
sed -i -E "s/cnt == [0-9.]+e6/cnt == ${v}e6/" sampler.h
cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" > /tmp/build_${data}_${v}.log 2>&1
if ! grep -q "Project1.exe" /tmp/build_${data}_${v}.log || grep -qi "error C\|error MSB" /tmp/build_${data}_${v}.log; then
  echo "$data $v BUILD_FAIL"; tail -5 /tmp/build_${data}_${v}.log; exit 1
fi
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
rm -f "$SAMP/${data}_stati_default.txt"
cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\run_${data}_${v}.log 2>&1"
if [ -f "$SAMP/${data}_stati_default.txt" ]; then
  mv -f "$SAMP/${data}_stati_default.txt" "$SAMP/${data}_stati_default_${v}e6.txt"
  cp -f "$SAMP/${data}_ours_default.json" "$SAMP/${data}_ours_default_${v}e6.json"
  agr=$(grep -o 'agr_size:[0-9]*' "$SAMP/${data}_stati_default_${v}e6.txt" | head -1 | cut -d: -f2)
  tt=$(grep -o 'total_time:[0-9.]*' "$SAMP/${data}_stati_default_${v}e6.txt" | head -1 | cut -d: -f2)
  en=$(grep -o '|enumerator::[0-9.]*' "$SAMP/${data}_stati_default_${v}e6.txt" | cut -d: -f3)
  au=$(grep -o '|auditor::[0-9.]*' "$SAMP/${data}_stati_default_${v}e6.txt" | cut -d: -f3)
  echo "$data $v OK agr=$agr enu=$en aud=$au total=$tt"
else
  echo "$data $v NO_OUTPUT"
fi
