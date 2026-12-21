#!/bin/bash
v="$1"
cd /mnt/d/project/Fd/Project1 || exit 1
sed -i -E "s/cnt == [0-9.]+e6/cnt == ${v}e6/" sampler.h
echo "patched: $(grep -n 'cnt == .*e6' sampler.h) $(date)" > /tmp/ss_${v}.log
cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" > /tmp/build_ss_${v}.log 2>&1
if ! grep -q "Project1.exe" /tmp/build_ss_${v}.log || grep -qi "error C\|error MSB" /tmp/build_ss_${v}.log; then
  echo "BUILD FAIL" >> /tmp/ss_${v}.log; echo "BUILD_FAIL end=$(date)" > /tmp/ss_${v}.done; exit 1
fi
echo "build ok $(date)" >> /tmp/ss_${v}.log
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
rm -f "$SAMP/ss_join_i_hd_cd_t_d_stati_default.txt"
/usr/bin/time -v /mnt/d/project/Fd/Project1/x64/Release/Project1.exe > /tmp/run_ss_${v}.log 2>/tmp/run_ss_${v}.time
rc=$?
if [ -f "$SAMP/ss_join_i_hd_cd_t_d_stati_default.txt" ]; then
  mv -f "$SAMP/ss_join_i_hd_cd_t_d_stati_default.txt" "$SAMP/ss_join_i_hd_cd_t_d_stati_default_${v}e6.txt"
  cp -f "$SAMP/ss_join_i_hd_cd_t_d_ours_default.json" "$SAMP/ss_join_i_hd_cd_t_d_ours_default_${v}e6.json"
fi
bash /mnt/d/project/Fd/Project1/scripts/_gen_summary.sh > /dev/null 2>&1
echo "exit=$rc end=$(date)" >> /tmp/ss_${v}.log
echo "exit=$rc end=$(date)" > /tmp/ss_${v}.done
