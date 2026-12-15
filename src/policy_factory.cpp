#include "pageforge/policy_factory.h"

#include "pageforge/lru.h"

namespace pageforge {

bool IsKnownPolicy(const std::string& name) {
  return name == "lru" || name == "clock" || name == "lru2" || name == "arc";
}

std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name) {
  if (name == "lru") {
    return std::make_unique<LruPolicy>();
  }
  // "clock", "lru2" and "arc" are valid policy names reserved for Part 2 and
  // are not implemented yet; return nullptr so the caller can say so.
  return nullptr;
}

}  // namespace pageforge
