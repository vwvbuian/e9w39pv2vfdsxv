#!/bin/bash
SAMP=/mnt/d/project/CudaRuntime1/pyro_compare/sampling
cd "$SAMP"
out=sampling_test.txt

getf() { # $1=file $2=pattern
  grep -o "$2" "$1" 2>/dev/null | head -1 | sed -E 's/^[^:]*:[^:]*://'
}
val() { # $1=file $2=key
  grep -o "${2}:[0-9.eE+-]*" "$1" 2>/dev/null | head -1 | cut -d: -f2
}
tval() { # $1=file $2=section
  grep -o "|${2}::[0-9.eE+-]*" "$1" 2>/dev/null | head -1 | cut -d: -f3
}

emit() {
  f="$1"
  label=$(echo "$f" | sed -E 's/.*_([0-9.]+e6)\.txt/\1/')
  ss=$(val "$f" sample_size)
  agr=$(val "$f" agr_size)
  lb=$(val "$f" lower_bound_afd)
  ob=$(val "$f" over_bound_afd)
  tt=$(val "$f" total_time)
  sm=$(tval "$f" sampler)
  en=$(tval "$f" enumerator)
  au=$(tval "$f" auditor)
  hs=$(tval "$f" hitting_sets)
  rf=$(tval "$f" refiner)
  printf "[%s]\n" "$label"
  printf "    sample_size: %s, agr_size: %s, lower_bound_afd: %s, over_bound_afd: %s, total_time: %s\n" "$ss" "$agr" "$lb" "$ob" "$tt"
  printf "    sampler: %s | enumerator: %s | auditor: %s | hitting_sets: %s | refiner: %s\n\n" "$sm" "$en" "$au" "$hs" "$rf"
}

section() {
  data="$1"; shift
  files="$@"
  printf "dataset: %s\n" "$data"
  printf "sampler: RANDOM, err_bound: 0.01\n\n"
  for f in $files; do
    [ -f "$f" ] || continue
    printf "%s\n" "$(val "$f" sample_size)|$f"
  done | sort -t'|' -k1,1g | cut -d'|' -f2 | while read -r f; do
    [ -n "$f" ] && emit "$f"
  done
}

{
  section "diabetic_30c (columns:30, records:101766)" \
    diabetic_30c_stati_default_*e6.txt
  section "ss_join_i_hd_cd_t_d (columns:97, records:1000000)" \
    ss_join_i_hd_cd_t_d_stati_default_*e6.txt
  section "adult (columns:15, records:32561)" \
    adult_stati_default_*e6.txt
} > "$out"
