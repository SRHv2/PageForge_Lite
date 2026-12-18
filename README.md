# PageForge Lite

A C++17 buffer-pool and index simulator (Advanced DBMS project).

## Status

| Part | What | Marks | State |
|------|------|-------|-------|
| 1 | Simulator core and LRU | 15 | **done** |
| 2 | Clock, LRU-2, ARC | 25 | **done** |
| 3 | Extendible hash index | 15 | pending |
| 4 | B+tree index | 20 | pending |
| 5 | Experiment and report | 25 | pending |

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
$ ./build/sim data/tiny.trace 3 lru
lru,3,4,20,17,4,0.1667
```

All four policies match Table 5 for `tiny.trace` with 3 frames:

```
lru,3,4,20,17,4,0.1667
clock,3,3,21,18,4,0.1250
lru2,3,9,15,12,3,0.3750
arc,3,6,18,15,4,0.2500
```

## Tests

```bash
ctest --test-dir build            # or: ./build/pageforge_tests
```

The suite covers the trace reader, the buffer-pool counting rules, each policy
on its own (Clock's hand, LRU-2's ordering, ARC's lists and p), and the
end-to-end `tiny.trace` result from Table 5 for all four policies.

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
src/                 implementations and the `sim` CLI (sim_main.cpp)
tests/               GoogleTest suite
data/                supplied traces and operation files, with expected/
docs/                arc_tiny_walkthrough.md: ARC's lists after every tiny.trace access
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
