#ifndef PAGEFORGE_POLICY_FACTORY_H
#define PAGEFORGE_POLICY_FACTORY_H

#include <memory>
#include <string>

#include "pageforge/policy.h"

namespace pageforge {

// Builds a replacement policy by name: "lru" | "clock" | "lru2" | "arc".
//
// Part 1 implements only "lru". The other three names are recognised as valid
// policies but are not yet available; this returns nullptr for them so the CLI
// can report a clear "not implemented yet" message. Parts 2 fills them in here
// without touching the buffer-pool loop or the CLI.
//
// Returns nullptr for an unknown name as well; the caller distinguishes the two
// cases with IsKnownPolicy().
std::unique_ptr<ReplacementPolicy> MakePolicy(const std::string& name);

// True if `name` is one of the four policy names in the brief.
bool IsKnownPolicy(const std::string& name);

}  // namespace pageforge

#endif  // PAGEFORGE_POLICY_FACTORY_H
