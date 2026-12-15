#ifndef PAGEFORGE_BUFFER_POOL_H
#define PAGEFORGE_BUFFER_POOL_H

#include <cstddef>
#include <string>
#include <unordered_set>

#include "pageforge/policy.h"
#include "pageforge/types.h"

namespace pageforge {

// Running counters for one simulation (brief, Section 2).
struct PoolStats {
  long long hits = 0;
  long long misses = 0;
  long long evictions = 0;
  long long writebacks = 0;

  // hits / (hits + misses); defined as 0 when there were no accesses.
  double HitRatio() const;
};

// A fixed-size buffer pool driven by a pluggable replacement policy.
//
// The pool owns residency and dirty state and all four counters; the policy
// owns only the choice of victim. This single Access() loop is shared by every
// policy and by both index simulators (Parts 3 and 4) unchanged.
//
// Simulation rules enforced here (brief, Section 3, "Common to all policies"):
//   * An access is a hit if the page is resident, otherwise a miss and the page
//     is loaded.
//   * On a miss with the pool full, the policy picks a victim: one eviction.
//   * A W access marks the page dirty, on a hit or on the load after a miss.
//   * Evicting a dirty page is one write-back and clears the dirty flag.
//   * Pages still resident at the end are not flushed and are not counted.
class BufferPool {
 public:
  // `frames` is the number of frames (one page per frame) and must be >= 1.
  // `policy` must outlive the pool; the pool keeps the policy's tracked set in
  // step with its own resident set.
  BufferPool(std::size_t frames, ReplacementPolicy& policy);

  // Simulates a single page access.
  void Access(PageId page, AccessKind kind);

  std::size_t frames() const { return frames_; }
  std::size_t resident() const { return resident_.size(); }
  const PoolStats& stats() const { return stats_; }

 private:
  std::size_t frames_;
  ReplacementPolicy& policy_;
  std::unordered_set<PageId> resident_;
  std::unordered_set<PageId> dirty_;
  PoolStats stats_;
};

}  // namespace pageforge

#endif  // PAGEFORGE_BUFFER_POOL_H
