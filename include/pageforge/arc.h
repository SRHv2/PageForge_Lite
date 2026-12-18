#ifndef PAGEFORGE_ARC_H
#define PAGEFORGE_ARC_H

#include <cstddef>
#include <list>
#include <unordered_map>

#include "pageforge/policy.h"
#include "pageforge/types.h"

namespace pageforge {

// Adaptive Replacement Cache (Megiddo and Modha, FAST 2003), brief Table 2.
//
// c = number of frames, p = 0 at the start (kept as a double).
//   T1: resident pages seen once recently      B1: ghosts evicted from T1
//   T2: resident pages seen at least twice     B2: ghosts evicted from T2
// Each list runs from LRU (front) to MRU (back). Ghosts hold page IDs only.
//
// The four cases of the paper, for a request x:
//   I   x in T1 or T2 (hit): move x to the MRU end of T2.
//   II  x in B1: p = min(p + max(|B2|/|B1|, 1), c); REPLACE; move x to T2 MRU.
//   III x in B2: p = max(p - max(|B1|/|B2|, 1), 0); REPLACE; move x to T2 MRU.
//   IV  x nowhere:
//       if |T1| + |B1| == c:
//         if |T1| < c: drop LRU of B1, REPLACE
//         else:        drop LRU of T1 (it leaves the cache, no ghost)
//       else if |T1| + |T2| + |B1| + |B2| >= c:
//         if the total == 2c: drop LRU of B2
//         REPLACE
//       put x at the MRU end of T1.
//   REPLACE: if |T1| >= 1 and (|T1| > p or (x in B2 and |T1| == p)),
//            move LRU of T1 to MRU of B1; else move LRU of T2 to MRU of B2.
//
// Mapping onto the pool's calls on a miss:
//   OnMiss(x)       adapts p (cases II/III), trims ghosts (case IV) and works
//                   out which resident page REPLACE (or the case IV drop) takes.
//   Evict()         returns that page. The pool only calls it when the pool is
//                   full, which is exactly when ARC needs a victim: once the
//                   pool fills, ghosts exist and |T1| + |T2| stays at c.
//   Remove(victim)  moves the victim to B1 / B2, or drops it.
//   RecordAccess(x) puts x in T2 (ghost hit) or T1 (new page).
// On a hit only RecordAccess(x) is called: case I.
class ArcPolicy : public ReplacementPolicy {
 public:
  explicit ArcPolicy(std::size_t frames);

  void OnMiss(PageId page) override;
  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return t1_.size() + t2_.size(); }

  // Introspection for tests and the walkthrough.
  double p() const { return p_; }
  const std::list<PageId>& t1() const { return t1_; }
  const std::list<PageId>& t2() const { return t2_; }
  const std::list<PageId>& b1() const { return b1_; }
  const std::list<PageId>& b2() const { return b2_; }

 private:
  enum class Where { kNone, kT1, kT2, kB1, kB2 };
  enum class Fate { kToB1, kToB2, kDrop };

  struct Entry {
    Where where;
    std::list<PageId>::iterator it;
  };

  Where Find(PageId page) const;
  std::list<PageId>& ListOf(Where w);
  void Unlink(PageId page);
  void PushMru(PageId page, Where w);
  void PopLruGhost(Where w);
  // Chooses the REPLACE victim for incoming page x (does not move it yet).
  void PlanReplace(bool x_in_b2);

  double c_;
  double p_ = 0.0;
  std::list<PageId> t1_, t2_, b1_, b2_;
  std::unordered_map<PageId, Entry> index_;

  // Set by OnMiss(), used by Evict() and Remove().
  bool planned_ = false;
  PageId victim_ = 0;
  Fate fate_ = Fate::kDrop;
};

}  // namespace pageforge

#endif  // PAGEFORGE_ARC_H
