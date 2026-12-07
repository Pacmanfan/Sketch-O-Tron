#!/bin/bash
# usage: sweep_cases.sh <binary> <outdir> "<case filters>" <lengths...>
# For each length L: the given cases in one process with the scratch directory's path exactly L characters long
# (SOT_LAB_ROOT, a relative path of components of at most 100 characters), SOT_MEMLAB=1.
bin=$1; out=$2; cases=$3; shift 3
mkdir -p "$out"
one() {
  L=$1
  d="$out/L$L"; rm -rf "$d"; mkdir -p "$d"
  root=$(python3 -c "
L=$L
s=''
while len(s) < L:
    n=min(100, L-len(s))
    if s and n >= 2: s+='/'+'x'*(n-1)
    elif s: s+='x'*n
    else: s+='r'+'x'*(n-1)
print(s[:L])")
  ( cd "$d" && SOT_MEMLAB=1 SOT_LAB_ROOT="$root" "$bin" $cases > out.log 2>&1; echo "exit=$?" >> out.log; echo "rootlen=${#root}" >> out.log; rm -rf "${root%%/*}" )
}
export -f one; export bin out cases
printf '%s\n' "$@" | xargs -P 12 -L 1 bash -c 'one "$@"' _
