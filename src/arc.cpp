#include "pageforge/arc.h"

#include <algorithm>
#include <stdexcept>

namespace pageforge {

ArcPolicy::ArcPolicy(std::size_t frames) : c_(static_cast<double>(frames)) {
  if (frames == 0) throw std::invalid_argument("arc needs at least one frame");
}

ArcPolicy::Where ArcPolicy::Find(PageId page) const {
  auto it = index_.find(page);
  return it == index_.end() ? Where::kNone : it->second.where;
}

std::list<PageId>& ArcPolicy::ListOf(Where w) {
  switch (w) {
    case Where::kT1: return t1_;
    case Where::kT2: return t2_;
    case Where::kB1: return b1_;
    case Where::kB2: return b2_;
    default: throw std::logic_error("arc: page is in no list");
  }
}

void ArcPolicy::Unlink(PageId page) {
  auto it = index_.find(page);
  if (it == index_.end()) return;
  ListOf(it->second.where).erase(it->second.it);
  index_.erase(it);
}

void ArcPolicy::PushMru(PageId page, Where w) {
  auto& list = ListOf(w);
  list.push_back(page);
  index_[page] = Entry{w, std::prev(list.end())};
}

void ArcPolicy::PopLruGhost(Where w) {
  auto& list = ListOf(w);
  if (list.empty()) return;
  index_.erase(list.front());
  list.pop_front();
}

void ArcPolicy::PlanReplace(bool x_in_b2) {
  const double t1 = static_cast<double>(t1_.size());
  if (!t1_.empty() && (t1 > p_ || (x_in_b2 && t1 == p_))) {
    victim_ = t1_.front();
    fate_ = Fate::kToB1;
  } else if (!t2_.empty()) {
    victim_ = t2_.front();
    fate_ = Fate::kToB2;
  } else {
    // Only reachable if T2 is empty and |T1| <= p; T1 must then hold the pages.
    victim_ = t1_.front();
    fate_ = Fate::kToB1;
  }
  planned_ = true;
}

void ArcPolicy::OnMiss(PageId x) {
  planned_ = false;
  const Where w = Find(x);
  const double b1 = static_cast<double>(b1_.size());
  const double b2 = static_cast<double>(b2_.size());

  if (w == Where::kB1) {  // case II
    p_ = std::min(p_ + std::max(b2 / b1, 1.0), c_);
    if (Size() >= c_) PlanReplace(false);
    return;
  }
  if (w == Where::kB2) {  // case III
    p_ = std::max(p_ - std::max(b1 / b2, 1.0), 0.0);
    if (Size() >= c_) PlanReplace(true);
    return;
  }

  // Case IV: x is in no list.
  const double l1 = static_cast<double>(t1_.size() + b1_.size());
  const double total = l1 + static_cast<double>(t2_.size() + b2_.size());
  if (l1 == c_) {
    if (static_cast<double>(t1_.size()) < c_) {
      PopLruGhost(Where::kB1);
      PlanReplace(false);
    } else {
      victim_ = t1_.front();  // |T1| == c and B1 is empty: drop T1's LRU
      fate_ = Fate::kDrop;
      planned_ = true;
    }
  } else if (total >= c_) {
    if (total == 2 * c_) PopLruGhost(Where::kB2);
    PlanReplace(false);
  }
}

PageId ArcPolicy::Evict() {
  if (!planned_) {
    // The pool only asks when it is full, which is when OnMiss() planned one.
    throw std::logic_error("arc: Evict() without a planned victim");
  }
  return victim_;
}

void ArcPolicy::Remove(PageId page) {
  const Where w = Find(page);
  if (w != Where::kT1 && w != Where::kT2) return;  // not resident
  Unlink(page);
  if (planned_ && page == victim_) {
    if (fate_ == Fate::kToB1) PushMru(page, Where::kB1);
    if (fate_ == Fate::kToB2) PushMru(page, Where::kB2);
    planned_ = false;
  }
}

void ArcPolicy::RecordAccess(PageId x) {
  const Where w = Find(x);
  if (w == Where::kNone) {  // case IV: new page
    PushMru(x, Where::kT1);
  } else {  // case I hit (T1/T2), or II/III load from a ghost list
    Unlink(x);
    PushMru(x, Where::kT2);
  }
  planned_ = false;
}

}  // namespace pageforge
