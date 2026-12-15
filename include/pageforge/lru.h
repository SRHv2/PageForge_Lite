#ifndef PAGEFORGE_LRU_H
#define PAGEFORGE_LRU_H

#include <cstddef>
#include <list>
#include <unordered_map>

#include "pageforge/policy.h"
#include "pageforge/types.h"

namespace pageforge {

// Least-Recently-Used policy (brief, Table 2).
//
// "Evict the least recently used page. Every access, hit or load, makes a page
//  the most recent."
//
// The pages are held in a list ordered from least-recently-used (front) to
// most-recently-used (back). A hash map gives O(1) lookup of each page's node
// so that a touch is a constant-time splice to the back.
class LruPolicy : public ReplacementPolicy {
 public:
  // Moves `page` to the most-recent end, inserting it if it is not yet tracked
  // (which is the "loaded after a miss" case).
  void RecordAccess(PageId page) override;

  // Returns the least-recently-used page without removing it. Must not be
  // called while empty.
  PageId Evict() override;

  // Drops `page` from the recency list. A no-op if it is not tracked.
  void Remove(PageId page) override;

  std::size_t Size() const override { return index_.size(); }

 private:
  // front() == least recently used, back() == most recently used.
  std::list<PageId> order_;
  std::unordered_map<PageId, std::list<PageId>::iterator> index_;
};

}  // namespace pageforge

#endif  // PAGEFORGE_LRU_H
