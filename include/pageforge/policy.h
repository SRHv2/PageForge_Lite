#ifndef PAGEFORGE_POLICY_H
#define PAGEFORGE_POLICY_H

#include <cstddef>

#include "pageforge/types.h"

namespace pageforge {

// Replacement-policy interface (brief, Table 1).
//
// Every policy implements exactly these four methods, so the buffer-pool loop
// can swap one policy for another without any change (see BufferPool::Access).
//
//   RecordAccess(page): called on every access to a resident page, and once
//                       when a page is loaded after a miss. This is the policy's
//                       hook to update its recency / reference bookkeeping.
//   Evict():            with the pool full on a miss, returns the page the
//                       policy chooses to remove. It only names the victim; the
//                       pool removes it and then calls Remove().
//   Remove(page):       forgets a page that has been evicted (or otherwise
//                       dropped), discarding any history the policy kept for it.
//   Size():             the number of pages the policy currently tracks as
//                       resident. The pool keeps this in step with its own
//                       resident set; it is handy for assertions and tests.
class ReplacementPolicy {
 public:
  virtual ~ReplacementPolicy() = default;

  virtual void RecordAccess(PageId page) = 0;
  virtual PageId Evict() = 0;
  virtual void Remove(PageId page) = 0;
  virtual std::size_t Size() const = 0;
};

}  // namespace pageforge

#endif  // PAGEFORGE_POLICY_H
