#!/bin/bash
# Validate all 11 datasets with current code (parallel + full validation stage),
# using the ENCODE inputs in ground_truth/ (same口径 as goldens).
PROJ=/mnt/d/project/Fd/Project1
OUT=/mnt/d/project/CudaRuntime1/pyro_compare/validate
mkdir -p "$OUT"
LOG=$PROJ/_validate11.log
: > "$LOG"

cd "$PROJ"
# Patch main.cpp into encode mode, folder=validate, no sample tag.
python3 - <<'PY'
import re
p="/mnt/d/project/Fd/Project1/main.cpp"
s=open(p).read()
s=re.sub(r'std::string data_prefix = .*?;', 'std::string data_prefix = "D:/download/pyro_run/ground_truth/";', s, count=1)
s=re.sub(r'pre\.preprocess_faster\(.*?\);', "pre.preprocess_faster(data_prefix + input_file + data_suffix, false, ',', ' ');", s, count=1)
s=re.sub(r'std::string folder = .*?;', 'std::string folder = "validate";', s, count=1)
s=re.sub(r'std::string sample_tag = .*?;', 'std::string sample_tag = "";', s, count=1)
open(p,"w").write(s)
print("patched main.cpp -> encode mode")
PY

# one full rebuild to pick up any header changes (parallel / full validation)
timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\_rebuild.bat" < /dev/null > /tmp/v11_fullbuild.log 2>&1
grep -q "Project1.vcxproj ->" /tmp/v11_fullbuild.log && echo "FULL BUILD OK $(date '+%T')" >> "$LOG" || echo "FULL BUILD FAIL" >> "$LOG"

while read -r name inp; do
  [ -z "$name" ] && continue
  cd "$PROJ"
  sed -i "s|std::string data_file = .*;|std::string data_file = \"$name\";|" main.cpp
  sed -i "s|std::string input_file = .*;|std::string input_file = \"$inp\";|" main.cpp
  timeout 1800 cmd.exe /c "D:\\project\\Fd\\Project1\\build_test.bat" < /dev/null > /tmp/v11_$name.build 2>&1
  if ! grep -q "Project1.vcxproj ->" /tmp/v11_$name.build; then echo "$name BUILD_FAIL $(date '+%T')" >> "$LOG"; continue; fi

  st="$OUT/${name}_stati_default.txt"
  js="$OUT/${name}_ours_default.json"
  rm -f "$st" "$js"
  t0=$(date +%s)
  cmd.exe /c "D:\\project\\Fd\\Project1\\x64\\Release\\Project1.exe > D:\\v11_${name}.log 2>&1" < /dev/null >/dev/null 2>&1 &
  ok=0
  for i in $(seq 1 10800); do
    if [ -f "$st" ] && grep -q "total_time\|whole:" "$st" 2>/dev/null; then ok=1; break; fi
    sleep 2
  done
  cmd.exe /c "taskkill /F /IM Project1.exe" < /dev/null >/dev/null 2>&1
  t1=$(date +%s)
  if [ "$ok" = "1" ]; then
    echo "$name OK cols/recs=$(grep -o 'column_size:[0-9]*,rec_size:[0-9]*' "$st"|head -1) $(grep -o 'agr_size:[0-9]*' "$st"|head -1) $(grep -o 'over_bound_afd:[0-9]*' "$st"|head -1) $(grep -o 'total_time:[0-9.eE+-]*' "$st"|head -1) wall=$((t1-t0))s $(date '+%T')" >> "$LOG"
  else
    echo "$name TIMEOUT wall=$((t1-t0))s $(date '+%T')" >> "$LOG"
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
ncvoter1024000 ncvoter1024000_encode
LIST
echo "ALL DONE $(date '+%T')" >> "$LOG"
