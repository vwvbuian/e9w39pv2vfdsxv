#!/bin/bash
PROJ=/mnt/d/project/Fd/Project1
LOG=$PROJ/_run_1e5.log
: > "$LOG"
while read -r name inp; do
  [ -z "$name" ] && continue
  cd "$PROJ"
  sed -i "s|std::string data_file = .*;|std::string data_file = \"$name\";|" main.cpp
  sed -i "s|std::string input_file = .*;|std::string input_file = \"$inp\";|" main.cpp
  timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > /tmp/b1e4_$name.log 2>&1
  if ! grep -q "Project1.vcxproj ->" /tmp/b1e4_$name.log; then echo "$name BUILD_FAIL" >> "$LOG"; continue; fi
  timeout 3600 cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\run1e4_${name}.log 2>&1" < /dev/null
  f=/mnt/d/project/CudaRuntime1/pyro_compare/sampling/${name}_stati_default_1e5.txt
  if [ -f "$f" ]; then
    echo "$name OK $(grep -o 'column_size:[0-9]*,rec_size:[0-9]*' $f) $(grep -o 'agr_size:[0-9]*' $f) $(grep -o 'sample_size:[0-9]*' $f) $(grep -o 'to_calculate:[0-9]*' $f) $(grep -o 'candidates:[0-9]*' $f) $(date '+%T')" >> "$LOG"
  else
    echo "$name NO_OUTPUT $(date '+%T')" >> "$LOG"
  fi
done <<'LIST'
adult adult_encode
diabetic_30c diabetic_30c_encode
LIST
echo "ALL DONE $(date '+%T')" >> "$LOG"
