#!/bin/zsh
# Compares a directory of op-9 cases (rest_probe --batch-cases, run through
# `ode_oracle.exe --batch`) case by case in step order and prints every case
# that differs, with its differing words — except the fields ours does not
# hold yet, given as grep patterns after the directory (e.g. the tyre's
# status.wearMult, '^  block 0 \+0x39c:').
#
#   tools/ode_oracle/batch_cmp.sh <dir> [pattern to ignore]...
#
# Prints a summary line: cases compared, cases differing, the first one.
root=${0:A:h:h:h}
dir=$1
shift
cmp=$root/build/macos-arm64-debug/tools/ode_oracle/ode_oracle_cmp
ignore=()
for p in "$@"; do ignore+=(-e "$p"); done
total=0 bad=0 first=""
for c in $(ls $dir/*.case | sort -t/ -k${#${(s:/:)dir}}n -V); do
  base=${c%.case}
  total=$((total + 1))
  out=$($cmp $c $base.result $base.ours 2>&1 | grep '^  ' | { if (( ${#ignore} )); then grep -v -E "${ignore[@]}"; else cat; fi })
  if [[ -n $out ]]; then
    bad=$((bad + 1))
    [[ -z $first ]] && first=${base:t}
    echo "== ${base:t}"
    echo "$out" | head -8
  fi
done
echo "compared $total cases, $bad differ${first:+, first $first}"
