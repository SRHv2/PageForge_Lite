#ifndef PAGEFORGE_CLOCK_H
#define PAGEFORGE_CLOCK_H

#include <cstddef>
#include <unordered_map>
#include <vector>

#include "pageforge/policy.h"
#include "pageforge/types.h"

namespace pageforge {

// Clock (second-chance) policy (brief, Table 2).
//
//   * N frames in a ring, each with a reference bit. The hand starts at frame 0.
//   * Free frames are filled in order 0, 1, 2, ... A loaded page gets bit 1.
//   * A hit sets the page's bit to 1.
//   * To evict, move the hand: if the bit is 1, clear it and advance; if it is
//     0, that page is the victim. The new page takes the victim's frame and the
//     hand moves one step past it.
//
// Evict() sweeps the hand and leaves it on the victim's frame. Remove() frees
// that frame, and the RecordAccess() that loads the new page puts it there and
// advances the hand by one.
class ClockPolicy : public ReplacementPolicy {
 public:
  explicit ClockPolicy(std::size_t frames);

  void RecordAccess(PageId page) override;
  PageId Evict() override;
  void Remove(PageId page) override;
  std::size_t Size() const override { return where_.size(); }

  // For tests: the frame the hand points at.
  std::size_t hand() const { return hand_; }

 private:
  struct Frame {
    bool used = false;
    PageId page = 0;
    bool ref = false;
  };

  std::vector<Frame> ring_;
  std::unordered_map<PageId, std::size_t> where_;  // page -> frame index
  std::size_t hand_ = 0;
  // Frame freed by the last eviction; the next loaded page goes there.
  bool have_victim_frame_ = false;
  std::size_t victim_frame_ = 0;
};

}  // namespace pageforge

#endif  // PAGEFORGE_CLOCK_H
