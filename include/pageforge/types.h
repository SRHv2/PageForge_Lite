#ifndef PAGEFORGE_TYPES_H
#define PAGEFORGE_TYPES_H

#include <cstdint>

namespace pageforge {

// A page identifier. Trace page ids are small, but index page-id counters
// (Parts 3 and 4) can grow, so we use a 64-bit signed integer throughout.
using PageId = long long;

// Access kind for a single buffer-pool touch.
enum class AccessKind { kRead, kWrite };

inline char AccessKindChar(AccessKind kind) {
  return kind == AccessKind::kWrite ? 'W' : 'R';
}

}  // namespace pageforge

#endif  // PAGEFORGE_TYPES_H
