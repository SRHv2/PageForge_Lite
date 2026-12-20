# Extendible hash on idx_tiny_hash.ops

The index after every operation of `idx_tiny_hash.ops`, to check by hand.
Bucket size 4, hash(k) = k, the low `global_depth` bits of a key pick the
directory entry. Page 0 is the directory.

Keys in binary: 4 = 00100, 8 = 01000, 12 = 01100, 16 = 10000, 20 = 10100,
1 = 00001, 3 = 00011, 5 = 00101.

## Start (not counted)

global depth 1. Directory: `0 -> p1`, `1 -> p2`. p1 and p2 are empty, local
depth 1. Next page id 3.

## Operations

| # | op | accesses | what happens |
|---|---|---|---|
| 1 | I 4 | 0R 1W | low bit 0 -> p1 = {4} |
| 2 | I 8 | 0R 1W | p1 = {4, 8} |
| 3 | I 12 | 0R 1W | p1 = {4, 8, 12} |
| 4 | I 16 | 0R 1W | p1 = {4, 8, 12, 16} (full) |
| 5 | I 20 | 0R | low bit 0 -> p1, full: **split 1** |
| | | 1W 3W 0W | local depth 1 = global depth 1, so **double**: global depth 2, directory `00->p1 01->p2 10->p1 11->p2`. New bucket p3. Move keys with bit 1 set: none (4, 8, 12, 16 all have bit 1 = 0). Entry `10` now points to p3. p1 and p3 get local depth 2. |
| | | 0R | retry: 20 low bits `00` -> p1, still full: **split 2** |
| | | 1W 4W 0W | local depth 2 = global depth 2, so **double**: global depth 3, directory `000->p1 001->p2 010->p3 011->p2 100->p1 101->p2 110->p3 111->p2`. New bucket p4. Move keys with bit 2 set: 4 and 12. p1 = {8, 16}, p4 = {4, 12}. Entry `100` now points to p4. p1 and p4 get local depth 3. |
| | | 0R 4W | retry: 20 low bits `100` -> p4 = {4, 12, 20} |
| 6 | I 1 | 0R 2W | `001` -> p2 = {1} |
| 7 | I 3 | 0R 2W | `011` -> p2 = {1, 3} |
| 8 | G 12 | 0R 4R | `100` -> p4, **found** |
| 9 | G 5 | 0R 2R | `101` -> p2, not found |
| 10 | D 8 | 0R 1W | `000` -> p1, found, removed: p1 = {16} |
| 11 | G 8 | 0R 1R | `000` -> p1, not found |

## End state

global depth 3, 4 buckets (p1, p2, p3, p4), 2 splits, 2 doublings,
1 get found, 30 accesses:

```
hash,3,4,2,2,1,30
```

The 30 accesses in order are `data/expected/idx_tiny_hash_page_accesses.txt`.
p2 keeps local depth 1 the whole time, so 4 directory entries point to it.
