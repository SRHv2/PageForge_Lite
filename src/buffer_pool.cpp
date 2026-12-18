#include "pageforge/buffer_pool.h"

#include <stdexcept>

namespace pageforge {

double PoolStats::HitRatio() const {
  const long long total = hits + misses;
  if (total == 0) return 0.0;
  return static_cast<double>(hits) / static_cast<double>(total);
}

BufferPool::BufferPool(std::size_t frames, ReplacementPolicy& policy)
    : frames_(frames), policy_(policy) {
  if (frames_ == 0) {
    throw std::invalid_argument("buffer pool needs at least one frame");
  }
}

void BufferPool::Access(PageId page, AccessKind kind) {
  if (resident_.count(page) != 0) {
    // Hit: the page is already resident.
    ++stats_.hits;
    policy_.RecordAccess(page);
  } else {
    // Miss: load the page, evicting first if the pool is full.
    ++stats_.misses;
    policy_.OnMiss(page);
    if (resident_.size() >= frames_) {
      const PageId victim = policy_.Evict();
      ++stats_.evictions;
      if (dirty_.erase(victim) != 0) {
        // The victim was dirty: one write-back, and the flag is cleared.
        ++stats_.writebacks;
      }
      resident_.erase(victim);
      policy_.Remove(victim);
    }
    resident_.insert(page);
    policy_.RecordAccess(page);
  }

  // A write marks the page dirty, whether it was a hit or a fresh load.
  if (kind == AccessKind::kWrite) {
    dirty_.insert(page);
  }
}

}  // namespace pageforge
