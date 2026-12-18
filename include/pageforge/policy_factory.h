#ifndef PAGEFORGE_POLICY_FACTORY_H
#define PAGEFORGE_POLICY_FACTORY_H

#include <cstddef>
#include <memory>
#include <string>

#include "pageforge/policy.h"

namespace pageforge {

// Builds a replacement policy by name: "lru" | "clock" | "lru2" | "arc".
// `frames` is the pool size; Clock needs it for its ring and ARC for c.
// Returns nullptr for an unknown name.
std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name,
                                              std::size_t frames);

// True if `name` is one of the four policy names in the brief.
bool IsKnownPolicy(const std::string& name);

}  // namespace pageforge

#endif  // PAGEFORGE_POLICY_FACTORY_H
