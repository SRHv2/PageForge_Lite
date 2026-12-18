#include "pageforge/policy_factory.h"

#include "pageforge/arc.h"
#include "pageforge/clock.h"
#include "pageforge/lru.h"
#include "pageforge/lru2.h"

namespace pageforge {

bool IsKnownPolicy(const std::string& name) {
  return name == "lru" || name == "clock" || name == "lru2" || name == "arc";
}

std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name,
                                              std::size_t frames) {
  if (name == "lru") return std::make_unique<LruPolicy>();
  if (name == "clock") return std::make_unique<ClockPolicy>(frames);
  if (name == "lru2") return std::make_unique<Lru2Policy>();
  if (name == "arc") return std::make_unique<ArcPolicy>(frames);
  return nullptr;
}

}  // namespace pageforge
