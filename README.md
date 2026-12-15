# PageForge Lite

A C++17 buffer-pool and index simulator (Advanced DBMS project).

## Status

| Part | What | Marks | State |
|------|------|-------|-------|
| 1 | Simulator core and LRU | 15 | **done** |
| 2 | Clock, LRU-2, ARC | 25 | pending |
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

Part 1 implements the `lru` policy. The names `clock`, `lru2` and `arc` are
accepted but report that they are not implemented yet; Part 2 adds them in
`MakePolicy` without touching the buffer-pool loop or the CLI.

## Tests

```bash
ctest --test-dir build            # or: ./build/pageforge_tests
```

The suite covers the trace reader, the LRU policy, the buffer-pool counting
rules, and the end-to-end `tiny.trace` result from Table 5.

## Layout

```
include/pageforge/   public headers
  types.h            PageId, AccessKind
  policy.h           ReplacementPolicy interface (brief, Table 1)
  lru.h              LRU policy
  buffer_pool.h      fixed-size pool, counting, the shared Access() loop
  trace.h            trace-file reader
  policy_factory.h   name -> policy
src/                 implementations and the `sim` CLI (sim_main.cpp)
tests/               GoogleTest suite
data/                supplied traces and operation files, with expected/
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
