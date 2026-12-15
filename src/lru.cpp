#include "pageforge/lru.h"

#include <cassert>

namespace pageforge {

void LruPolicy::RecordAccess(PageId page) {
  auto it = index_.find(page);
  if (it != index_.end()) {
    // Already tracked: splice its node to the most-recent end.
    order_.splice(order_.end(), order_, it->second);
  } else {
    // Newly loaded page becomes the most recent.
    order_.push_back(page);
    index_.emplace(page, std::prev(order_.end()));
  }
}

PageId LruPolicy::Evict() {
  assert(!order_.empty() && "Evict() called with no resident pages");
  return order_.front();
}

void LruPolicy::Remove(PageId page) {
  auto it = index_.find(page);
  if (it == index_.end()) return;
  order_.erase(it->second);
  index_.erase(it);
}

}  // namespace pageforge
