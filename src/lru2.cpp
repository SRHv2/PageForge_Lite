#include "pageforge/lru2.h"

#include <stdexcept>

namespace pageforge {

void Lru2Policy::RecordAccess(PageId page) {
  const long long t = now_++;
  auto it = hist_.find(page);
  if (it == hist_.end()) {
    History h{t, -1};
    hist_.emplace(page, h);
    order_.insert({KeyOf(h), page});
    return;
  }
  History& h = it->second;
  order_.erase({KeyOf(h), page});
  h.prev = h.last;
  h.last = t;
  order_.insert({KeyOf(h), page});
}

PageId Lru2Policy::Evict() {
  if (order_.empty()) throw std::logic_error("lru2: Evict() with no pages");
  return order_.begin()->second;
}

void Lru2Policy::Remove(PageId page) {
  auto it = hist_.find(page);
  if (it == hist_.end()) return;
  order_.erase({KeyOf(it->second), page});
  hist_.erase(it);  // history is deleted on eviction
}

}  // namespace pageforge
