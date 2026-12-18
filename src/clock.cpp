#include "pageforge/clock.h"

#include <stdexcept>

namespace pageforge {

ClockPolicy::ClockPolicy(std::size_t frames) : ring_(frames) {
  if (frames == 0) throw std::invalid_argument("clock needs at least one frame");
}

void ClockPolicy::RecordAccess(PageId page) {
  auto it = where_.find(page);
  if (it != where_.end()) {
    ring_[it->second].ref = true;  // hit: give it a second chance
    return;
  }

  // Load. After an eviction the page takes the victim's frame and the hand
  // steps past it; otherwise it takes the lowest free frame and the hand stays.
  std::size_t slot;
  if (have_victim_frame_) {
    slot = victim_frame_;
    have_victim_frame_ = false;
    hand_ = (slot + 1) % ring_.size();
  } else {
    slot = 0;
    while (slot < ring_.size() && ring_[slot].used) ++slot;
    if (slot == ring_.size()) {
      throw std::logic_error("clock: load with no free frame");
    }
  }
  ring_[slot] = Frame{true, page, true};
  where_[page] = slot;
}

PageId ClockPolicy::Evict() {
  if (where_.empty()) throw std::logic_error("clock: Evict() with no pages");
  for (;;) {
    Frame& f = ring_[hand_];
    if (f.used && !f.ref) {
      victim_frame_ = hand_;
      have_victim_frame_ = true;
      return f.page;  // the hand stays on the victim's frame
    }
    f.ref = false;
    hand_ = (hand_ + 1) % ring_.size();
  }
}

void ClockPolicy::Remove(PageId page) {
  auto it = where_.find(page);
  if (it == where_.end()) return;
  ring_[it->second] = Frame{};
  where_.erase(it);
}

}  // namespace pageforge
