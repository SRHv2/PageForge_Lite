# ARC on tiny.trace with 3 frames

The brief asks for T1, T2, B1 and B2 to be drawn by hand for `tiny.trace`
before ARC is coded. This table is the state after each access, as the
`ArcPolicy` class produces it, to check a paper drawing against. Lists run from
LRU (left) to MRU (right). c = 3, p starts at 0.

| t | access | result | T1 | T2 | B1 | B2 | p |
|---|---|---|---|---|---|---|---|
| 0 | 1R | miss | 1 | - | - | - | 0 |
| 1 | 2R | miss | 1 2 | - | - | - | 0 |
| 2 | 3W | miss | 1 2 3 | - | - | - | 0 |
| 3 | 1R | hit | 2 3 | 1 | - | - | 0 |
| 4 | 4R | miss, evict | 3 4 | 1 | 2 | - | 0 |
| 5 | 2R | miss, evict + write-back | 4 | 1 2 | 3 | - | 1 |
| 6 | 5W | miss, evict | 4 5 | 2 | 3 | 1 | 1 |
| 7 | 1R | miss, evict | 5 | 2 1 | 3 4 | - | 0 |
| 8 | 2R | hit | 5 | 1 2 | 3 4 | - | 0 |
| 9 | 3R | miss, evict | 5 | 2 3 | 4 | 1 | 1 |
| 10 | 4W | miss, evict | 5 | 3 4 | - | 1 2 | 2 |
| 11 | 5R | hit | - | 3 4 5 | - | 1 2 | 2 |
| 12 | 1R | miss, evict | - | 4 5 1 | - | 2 3 | 1 |
| 13 | 6R | miss, evict + write-back | 6 | 5 1 | - | 2 3 4 | 1 |
| 14 | 2R | miss, evict | - | 5 1 2 | 6 | 3 4 | 0 |
| 15 | 1W | hit | - | 5 2 1 | 6 | 3 4 | 0 |
| 16 | 3R | miss, evict + write-back | - | 2 1 3 | 6 | 4 5 | 0 |
| 17 | 7R | miss, evict | 7 | 1 3 | 6 | 5 2 | 0 |
| 18 | 1R | hit | 7 | 3 1 | 6 | 5 2 | 0 |
| 19 | 2R | miss, evict | - | 3 1 2 | 6 7 | 5 | 0 |
| 20 | 3R | hit | - | 1 2 3 | 6 7 | 5 | 0 |
| 21 | 4R | miss, evict + write-back | 4 | 2 3 | 6 7 | 1 | 0 |
| 22 | 5R | miss, evict | 5 | 2 3 | 7 4 | 1 | 0 |
| 23 | 1R | miss, evict | - | 2 3 1 | 7 4 5 | - | 0 |

Totals: 6 hits, 18 misses, 15 evictions, 4 write-backs (Table 5: 6, 18, 15, 4).

## Steps worth explaining in the viva

- **t=3, 1R (hit in T1).** Case I: page 1 moves to the MRU end of T2.
- **t=4, 4R.** Case IV. |T1|+|B1| = 2 < c, and the total is 3 ≥ c, so REPLACE runs:
  |T1| = 2 > p = 0, so T1's LRU (2) goes to B1.
- **t=5, 2R (B1 hit).** Case II: p += max(|B2|/|B1|, 1) = max(0/1, 1) = 1. REPLACE:
  |T1| = 2 > 1, so T1's LRU (3, dirty from 3W) goes to B1 with a write-back. 2 loads into T2.
- **t=6, 5W.** Case IV, REPLACE: |T1| = 1 is not > p = 1 and 5 is not in B2, so T2's
  LRU (1) goes to B2.
- **t=7, 1R (B2 hit).** Case III: p −= max(|B1|/|B2|, 1) = 1, so p = 0. REPLACE with
  x in B2: |T1| = 2 > 0, so T1's LRU (4) goes to B1.
- **t=10, 4W (B1 hit).** p = 1 + max(|B2|/|B1|, 1) = 1 + max(1/1, 1) = 2.
- **t=13, 6R.** Case IV with T1 empty: REPLACE takes T2's LRU (4, dirty from 4W), so a write-back.
- **t=14, 2R (B2 hit).** B1 is empty and B2 = 2 3 4, so p = max(1 − max(0/3, 1), 0) = 0.
  The max(…, 1) means p always moves by at least 1; the ratio only matters when
  the other ghost list is longer.

Every miss once the pool is full is one eviction, including the case IV drop of
T1's LRU when |T1| = c and B1 is empty (it never happens on this trace).
