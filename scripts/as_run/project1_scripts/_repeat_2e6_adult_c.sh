#!/bin/bash
PROJ=/mnt/d/project/Fd/Project1
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
LOG=$PROJ/_repeat_2e6_adult_c.log
: > "$LOG"
for name in adult; do
  cd "$PROJ"
  sed -i "s|std::string data_file = .*;|std::string data_file = \"$name\";|" main.cpp
  sed -i "s|std::string input_file = .*;|std::string input_file = \"${name}_encode\";|" main.cpp
  timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > /tmp/brep_$name.log 2>&1
  grep -q "Project1.vcxproj ->" /tmp/brep_$name.log || { echo "$name BUILD_FAIL" >> "$LOG"; continue; }
  for rep in 11 12 13 14 15; do
    st="$SAMP/${name}_stati_default_2e6.txt"
    js="$SAMP/${name}_ours_default_2e6.json"
    rm -f "$st" "$js"
    cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\rep_${name}_${rep}.log 2>&1" < /dev/null > /dev/null 2>&1 &
    ok=0
    for i in $(seq 1 1800); do
      if [ -f "$st" ] && grep -q "total_time" "$st" 2>/dev/null; then ok=1; break; fi
      sleep 2
    done
    cmd.exe /c "taskkill /F /IM Project1.exe" < /dev/null >/dev/null 2>&1
    pkill -f "rep_${name}_${rep}" 2>/dev/null
    if [ "$ok" = "1" ]; then
      mv -f "$js" "$SAMP/${name}_ours_default_2e6_rep${rep}.json"
      mv -f "$st" "$SAMP/${name}_stati_default_2e6_rep${rep}.txt"
      echo "$name rep$rep OK $(grep -o 'agr_size:[0-9]*' $SAMP/${name}_stati_default_2e6_rep${rep}.txt) $(grep -o 'to_calculate:[0-9]*' $SAMP/${name}_stati_default_2e6_rep${rep}.txt) $(grep -o 'candidates:[0-9]*' $SAMP/${name}_stati_default_2e6_rep${rep}.txt) $(date '+%T')" >> "$LOG"
    else
      echo "$name rep$rep TIMEOUT $(date '+%T')" >> "$LOG"
    fi
  done
done
echo "ALL DONE $(date '+%T')" >> "$LOG"
