#!/bin/bash
# usage: sweep.sh <binary> <outdir> <lengths...>
# For each root length L: the nine model cases in one process ("all") and each alone.
bin=$1; out=$2; shift 2
cases="memory_looks_in_any_order_on_a_model memory_lines_after_a_wifi_cycle memory_with_the_access_point_on_a_conversion memory_line_drawings_go_through_an_access_point_cycle memory_a_phone_upload_keeps memory_a_line_drawing_on_a_split_heap memory_a_phone_picture_is_imported memory_a_vector_artwork_converts memory_every_profile_in_turn"
mkdir -p "$out"
one() {
  L=$1; mode=$2; shift 2
  d="$out/L$L/$mode"; mkdir -p "$d"
  root=$(printf 'r%*s' $((L-1)) '' | tr ' ' 'x')
  ( cd "$d" && SOT_MEMLAB=1 SOT_LAB_ROOT="$root" "$bin" "$@" > out.log 2>&1; echo "exit=$?" >> out.log; rm -rf "$root" )
}
export -f one; export bin out
for L in "$@"; do
  echo "$L all $cases"
  for c in $cases; do echo "$L alone-$c $c"; done
done | xargs -P 14 -L 1 bash -c 'one "$@"' _
