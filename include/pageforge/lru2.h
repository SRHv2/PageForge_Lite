#ifndef PAGEFORGE_LRU2_H
#define PAGEFORGE_LRU2_H

#include <cstddef>
#include <set>
#include <unordered_map>
#include <utility>

#include "pageforge/policy.h"
#include "pageforge/types.h"

namespace pageforge {

// LRU-2 (LRU-K with K = 2) policy (brief, Table 2).
//
//   * Keep the last 2 access times of each resident page. Time is the 0-based
//     position of the access in the trace.
//   * Pages with fewer than 2 accesses are evicted first, the one with the
//     earliest first access going first.
//   * Otherwise evict the page whose second most recent access is the oldest.
//   * History is deleted when a page is evicted.
//
// RecordAccess() is called exactly once per access (hit or load), so an
// internal counter that it bumps is the 0-based access number. Comment lines
// are not accesses, but only the order of the times matters, so this gives the
// same victims as numbering trace lines.
//
// Victims come from an ordered set keyed by (has_two, time): pages with one
// access (has_two = 0) sort before pages with two, and within a group the
// oldest time comes first. Times are unique, so there are no ties.
class Lru2Policy : public ReplacementPolicy {
 public:
  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return hist_.size(); }

 private:
  struct History {
    long long last = -1;  // most recent access time
    long long prev = -1;  // second most recent, -1 if only one access
  };
  using Key = std::pair<int, long long>;  // (has_two, time used for ordering)

  static Key KeyOf(const History& h) {
    return h.prev < 0 ? Key{0, h.last} : Key{1, h.prev};
  }

  long long now_ = 0;
  std::unordered_map<PageId, History> hist_;
  std::set<std::pair<Key, PageId>> order_;
};

}  // namespace pageforge

#endif  // PAGEFORGE_LRU2_H
