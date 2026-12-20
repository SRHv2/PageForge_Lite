#!/usr/bin/env bash
# Supporting check for the report (not one of the 48 runs): replays only the
# lookup phase of idx_point on the B+tree, from an empty pool, to show that
# LRU-2's poor index result comes from pages left over from the insert phase.
#
# Usage: scripts/lru2_phase_check.sh [build_dir]
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
build="${1:-$root/build}"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

"$build/index_sim" "$root/traces/idx_point.ops" btree 128 lru --dump \
  | grep -E '^[0-9]+ [RW]$' > "$tmp/all.trace"
height="$("$build/index_sim" "$root/traces/idx_point.ops" btree 128 lru | head -1 | cut -d, -f2)"
gets="$(grep -c '^G' "$root/traces/idx_point.ops")"
# Every get reads one node per level, and the gets come last in the file.
tail -n $(( gets * height )) "$tmp/all.trace" > "$tmp/lookups.trace"

echo "# full run (inserts then lookups), 128 frames"
for p in lru lru2 arc; do "$build/index_sim" "$root/traces/idx_point.ops" btree 128 "$p" | tail -1; done
echo "# lookup phase only, empty pool, 128 frames"
for p in lru lru2 arc; do "$build/sim" "$tmp/lookups.trace" 128 "$p"; done
