#!/bin/bash
PROJ=/mnt/d/project/Fd/Project1
EXP=/mnt/d/project/CudaRuntime1/pyro_compare/expand
LOG=$PROJ/_expand.log
: > "$LOG"
while read -r name inp; do
  [ -z "$name" ] && continue
  cd "$PROJ"
  sed -i "s|std::string data_file = .*;|std::string data_file = \"$name\";|" main.cpp
  sed -i "s|std::string input_file = .*;|std::string input_file = \"$inp\";|" main.cpp
  timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > /tmp/be_$name.log 2>&1
  if ! grep -q "Project1.vcxproj ->" /tmp/be_$name.log; then echo "$name BUILD_FAIL" >> "$LOG"; continue; fi
  rm -f "$EXP/${name}_stati_default.txt" "$EXP/${name}_ours_default.json"
  timeout 10800 cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\exp_${name}.log 2>&1" < /dev/null
  if [ -f "$EXP/${name}_stati_default.txt" ]; then
    echo "$name OK $(grep -o 'agr_size:[0-9]*' "$EXP/${name}_stati_default.txt") $(grep -o 'to_calculate:[0-9]*' "$EXP/${name}_stati_default.txt") $(grep -o 'candidates:[0-9]*' "$EXP/${name}_stati_default.txt") $(date '+%T')" >> "$LOG"
  else
    echo "$name NO_OUTPUT $(date '+%T')" >> "$LOG"
  fi
done <<'LIST'
adult adult_encode
diabetic_30c diabetic_30c_encode
atom atom_encode
fd-reduced-30 fd-reduced-30
struct_sheet struct_sheet_range_encode
store_sales store_sales_encode
tpcds_1 inv_join_w_i_d_encode
tpcds_2 cc_join_ss
tpcds_3 ss_join_i_d_t_hd_cd_encode
ditag_feature ditag_feature_encode
LIST
echo "ALL DONE $(date '+%T')" >> "$LOG"
