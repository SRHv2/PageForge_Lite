#!/usr/bin/env bash
# Part 5: run the 48 experiments from the brief (Section 6) and write one CSV.
#
#   3 buffer traces x 4 policies x {32,128} frames          = 24 runs
#   idx_point x {hash,btree} x 4 policies x {32,128} frames = 16 runs
#   idx_range x btree x 4 policies x {32,128} frames        =  8 runs
#
# Usage: scripts/run_experiments.sh [build_dir] [out_csv]
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$root/build}"
out="${2:-$root/results/results.csv}"
traces="$root/traces"
policies=(lru clock lru2 arc)
frames_list=(32 128)

mkdir -p "$(dirname "$out")"
echo "workload,index,policy,frames,hits,misses,evictions,writebacks,hit_ratio,structure" > "$out"

for t in zipf_reads scan_pollution mixed; do
  for f in "${frames_list[@]}"; do
    for p in "${policies[@]}"; do
      line="$("$build/sim" "$traces/$t.trace" "$f" "$p")"
      echo "$t,-,${line}," >> "$out"
    done
  done
done

run_index() {  # ops index
  local ops="$1" idx="$2" f p out_lines structure pool
  for f in "${frames_list[@]}"; do
    for p in "${policies[@]}"; do
      out_lines="$("$build/index_sim" "$traces/$ops.ops" "$idx" "$f" "$p")"
      structure="$(sed -n 1p <<<"$out_lines")"
      pool="$(sed -n 2p <<<"$out_lines")"
      # The structure line has commas; keep it as one quoted field.
      echo "$ops,$idx,$pool,\"$structure\"" >> "$out"
    done
  done
}
run_index idx_point hash
run_index idx_point btree
run_index idx_range btree

runs=$(( $(wc -l < "$out") - 1 ))
echo "wrote $runs runs to $out"
[ "$runs" -eq 48 ] || { echo "expected 48 runs" >&2; exit 1; }
