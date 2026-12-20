# PageForge Lite

A C++17 buffer-pool and index simulator (Advanced DBMS project).

## Status

| Part | What | Marks | State |
|------|------|-------|-------|
| 1 | Simulator core and LRU | 15 | **done** |
| 2 | Clock, LRU-2, ARC | 25 | **done** |
| 3 | Extendible hash index | 15 | **done** |
| 4 | B+tree index | 20 | **done** |
| 5 | Experiment and report | 25 | **done** |

## Build

```bash
cmake -S . -B build
cmake --build build -j
```

This fetches GoogleTest via CMake `FetchContent` (needs network on the first
configure).

### AddressSanitizer

```bash
cmake -S . -B build-asan -DPAGEFORGE_ASAN=ON
cmake --build build-asan -j
```

## Run the simulator

```bash
./build/sim <trace_file> <frames> <policy>      # policy = lru | clock | lru2 | arc
```

It prints exactly one line:

```
<policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
```

`hit_ratio` is `hits / (hits + misses)` to 4 decimals. Example, matching the
brief's Table 5 for `tiny.trace` with 3 frames:

```
$ ./build/sim traces/tiny.trace 3 lru
lru,3,4,20,17,4,0.1667
```

All four policies match Table 5 for `tiny.trace` with 3 frames:

```
lru,3,4,20,17,4,0.1667
clock,3,3,21,18,4,0.1250
lru2,3,9,15,12,3,0.3750
arc,3,6,18,15,4,0.2500
```

## Run the index simulator

```bash
./build/index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
```

It prints the structure line, then the same buffer-pool line as `sim`.
`--dump` first prints every page access as `<page_id> <R|W>`. For both tiny
files the structure line is the one the brief requires, and the dump matches
`expected/idx_tiny_hash_page_accesses.txt` and
`expected/idx_tiny_btree_page_accesses.txt` line by line:

```
$ ./build/index_sim traces/idx_tiny_hash.ops hash 3 lru
hash,3,4,2,2,1,30
lru,3,24,6,3,3,0.8000

$ ./build/index_sim traces/idx_tiny_btree.ops btree 3 lru
btree,3,9,5,1,1,8,56
lru,3,39,17,14,9,0.6964
```

The hash index rejects `S` (range scan) operations with an error.

## Tests

```bash
ctest --test-dir build            # or: ./build/pageforge_tests
```

The suite covers the trace reader, the buffer-pool counting rules, each policy
on its own (Clock's hand, LRU-2's ordering, ARC's lists and p), and the
end-to-end `tiny.trace` result from Table 5 for all four policies, and the
extendible hash (start state, the accesses of each operation, splits with and
without doubling, and the tiny hash structure line and `--dump` sequence), and
the B+tree (start state, leaf split and new root, separator routing, lazy
delete, range scans across leaf links, and the tiny B+tree structure line and
`--dump` sequence).

## Layout

```
include/pageforge/   public headers
  types.h            PageId, AccessKind
  policy.h           ReplacementPolicy interface (brief, Table 1)
  lru.h              LRU policy
  clock.h            Clock policy
  lru2.h             LRU-2 policy
  arc.h              ARC policy
  buffer_pool.h      fixed-size pool, counting, the shared Access() loop
  trace.h            trace-file reader
  policy_factory.h   name -> policy
  ops.h              operations-file reader (I / G / D / S)
  extendible_hash.h  extendible hash index
  bplus_tree.h       B+tree index
src/                 implementations, the `sim` CLI (sim_main.cpp) and the
                     `index_sim` CLI (index_sim_main.cpp)
tests/               GoogleTest suite
traces/              supplied traces and operation files (brief, Section 4)
expected/            expected --dump page-access sequences for the tiny index files
scripts/             run_experiments.sh (48 runs), make_graphs.py, build_report.py,
                     lru2_phase_check.sh
results/             results.csv and the report graphs
report/              report.src.html (text), report.html and PageForge_Lite_Report.pdf
docs/                arc_tiny_walkthrough.md: ARC's lists after every tiny.trace access
                     hash_tiny_walkthrough.md: the hash index after every tiny op
```

## Design notes (Part 1)

- **`ReplacementPolicy`** is the four-method interface from Table 1
  (`RecordAccess`, `Evict`, `Remove`, `Size`). `Evict()` only *names* the
  victim; the pool removes it and then calls `Remove()`.
- **`BufferPool::Access()`** is the single loop every policy shares. The pool
  owns residency, dirty bits and all four counters; the policy owns only victim
  choice. This keeps the loop identical across policies, as the brief requires.
- The counting follows Section 3 exactly: a miss on a full pool is one
  eviction; a dirty victim is one write-back and clears the flag; a `W` marks
  the page dirty on a hit or on the load after a miss; pages still resident at
  the end are not flushed and not counted.

## Design notes (Part 2)

- **Clock** keeps a ring of `frames` slots with a reference bit each. `Evict()`
  sweeps the hand (clearing 1-bits) and leaves it on the victim's frame;
  `Remove()` frees that frame; the loading `RecordAccess()` puts the new page
  there with bit 1 and moves the hand one step past it. Before the pool is
  full, pages fill the lowest free frame and the hand stays at 0.
- **LRU-2** keeps the last two access times per resident page. `RecordAccess()`
  runs once per access, so an internal counter gives the access time. Victims
  come from an ordered set keyed by `(has_two_accesses, time)`: one-access pages
  sort first by their only access, the rest by their second most recent
  access. `Remove()` deletes the history.
- **ARC** follows the four cases of Megiddo and Modha, with `p` as a `double`.
  It needs one thing Table 1 does not give: on a miss it must know the incoming
  page *before* picking a victim (a ghost hit adapts `p`, and REPLACE checks
  `x in B2`). So `ReplacementPolicy` has one optional hook, `OnMiss(page)`,
  with an empty default. The pool calls it on every miss, before `Evict()`,
  whatever the policy, so the loop is still the same for all four. LRU, Clock
  and LRU-2 do not override it. In ARC, `OnMiss` adapts `p`, trims the ghost
  lists and plans the victim; `Evict()` returns it; `Remove()` moves it to B1
  or B2 (or drops it, in the |T1| = c case); `RecordAccess()` puts the page in
  T1 or T2. See `docs/arc_tiny_walkthrough.md`.
- `MakePolicy(name, frames)` now takes the frame count, which Clock (ring size)
  and ARC (c) need.

## Design notes (Part 3)

- **`ExtendibleHash`** keeps the real keys in plain vectors: a `directory_`
  (entry -> bucket index) and a list of `Bucket {page, local_depth, keys}`.
  The buffer pool never sees keys, only page ids.
- Every page touch goes through one private helper, `Touch(page, R|W)`. It
  calls `BufferPool::Access()` (so the pool and policies are reused unchanged)
  and appends the access to `log()`. `accesses` is the log's length and
  `--dump` simply prints the log.
- **Insert** is a loop: R directory; if the key is there or the bucket has room,
  W bucket and stop; otherwise `Split()` and go round again. One insert can
  therefore split more than once, as key 20 does in the tiny file.
- **Split** follows the brief's order: double the directory if local depth ==
  global depth (the new half copies the old half); give the new bucket the next
  page id; move keys whose bit `local_depth` is 1; repoint directory entries
  that had that bit set; both buckets get local depth + 1; then W old bucket,
  W new bucket, W directory.
- **Delete** never merges buckets or shrinks the directory (brief, Table 3).
- See `docs/hash_tiny_walkthrough.md` for the index after every tiny operation.

## Design notes (Part 4)

- **`BPlusTree`** keeps its nodes in a `std::vector<Node>`. Each node has a
  page id, a leaf flag, sorted keys, child indices (internal nodes) and a
  next-leaf index (leaves). It uses the same `Touch(page, R|W)` pattern as the
  hash, so every access goes through `BufferPool::Access()` and into `log()`.
- **Routing:** the child slot is the number of keys `<= k`
  (`std::upper_bound`), so a key equal to a separator goes right.
- **`Descend(key)`** reads (R) every internal node from the root and returns the
  path. The caller then touches the leaf: R for Get and range scans, W for
  Insert, and W or R for Delete depending on whether the key is found.
- **Insert** writes the leaf even when the key is already there, then stops.
  At 5 keys the leaf splits: the left keeps 3, a new right leaf takes 2 and the
  old next pointer, and W new leaf. The right leaf's first key is copied up.
- **`InsertIntoParent`** walks back up the saved path. It does W parent and
  inserts the separator right after the pointer to the left child. If the
  parent then has 5 keys, the left keeps 2, the middle key moves up, a new node
  takes the last 2 keys and 3 children, W new node, and the loop repeats one
  level up. If the root splits, a new root with one key is made and written
  last, so page ids follow the order the brief requires (new leaf first, new
  root last).
- **Delete** is lazy: no borrowing or merging, so leaves can end up empty. A
  range scan just passes through an empty leaf, because "every key is <= hi"
  holds for it.
- **Range scan** goes to the leaf for `lo`, counts keys in `[lo, hi]`, and
  follows next-leaf links (R each) until it meets a key above `hi` or runs out
  of leaves. `range_keys` is the total over all scans.

## Part 5: experiment and report

```bash
scripts/run_experiments.sh          # 48 runs -> results/results.csv
python3 scripts/make_graphs.py      # results/fig1..fig3 (needs matplotlib)
python3 scripts/build_report.py --team "Names"   # report/report.html + PDF (uses Chrome if installed)
scripts/lru2_phase_check.sh         # LRU-2 on the B+tree lookup phase alone
```

The report is `report/PageForge_Lite_Report.pdf`. Its text is in
`report/report.src.html`; the results table is filled in from
`results/results.csv` when it is built, so the two cannot disagree.
In short: ARC is best on every index run and ties LRU-2 on
`scan_pollution`; LRU-2 is best on `zipf_reads` and `mixed` but worst on the
indexes, because pages from the insert phase take over its pool. The
recommendations are ARC + extendible hash for the edge device and the
fast-lookup application, and ARC + B+tree for the analytics user.
