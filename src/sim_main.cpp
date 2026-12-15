// sim: buffer-pool replacement-policy simulator (brief, Section 2).
//
//   ./sim <trace_file> <frames> <policy>
//   policy = lru | clock | lru2 | arc   (Part 1 implements lru)
//
// Prints exactly one line the instructor's script can compare:
//   <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
// hit_ratio is hits/(hits+misses), to 4 decimals.

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "pageforge/buffer_pool.h"
#include "pageforge/policy_factory.h"
#include "pageforge/trace.h"

namespace {

int Usage(const char* prog) {
  std::fprintf(stderr,
               "usage: %s <trace_file> <frames> <policy>\n"
               "  policy = lru | clock | lru2 | arc\n",
               prog);
  return 2;
}

// Parses a strictly positive frame count. Returns 0 on failure.
std::size_t ParseFrames(const std::string& text) {
  try {
    const long long value = std::stoll(text);
    if (value <= 0) return 0;
    return static_cast<std::size_t>(value);
  } catch (const std::exception&) {
    return 0;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 4) return Usage(argv[0]);

  const std::string trace_path = argv[1];
  const std::string frames_text = argv[2];
  const std::string policy_name = argv[3];

  const std::size_t frames = ParseFrames(frames_text);
  if (frames == 0) {
    std::fprintf(stderr, "error: <frames> must be a positive integer, got \"%s\"\n",
                 frames_text.c_str());
    return 2;
  }

  if (!pageforge::IsKnownPolicy(policy_name)) {
    std::fprintf(stderr, "error: unknown policy \"%s\" (expected lru|clock|lru2|arc)\n",
                 policy_name.c_str());
    return 2;
  }

  auto policy = pageforge::MakePolicy(policy_name);
  if (!policy) {
    std::fprintf(stderr, "error: policy \"%s\" is not implemented yet (Part 2)\n",
                 policy_name.c_str());
    return 2;
  }

  try {
    const auto trace = pageforge::ReadTraceFile(trace_path);

    pageforge::BufferPool pool(frames, *policy);
    for (const auto& entry : trace) {
      pool.Access(entry.page, entry.kind);
    }

    const auto& s = pool.stats();
    std::printf("%s,%zu,%lld,%lld,%lld,%lld,%.4f\n", policy_name.c_str(), frames,
                s.hits, s.misses, s.evictions, s.writebacks, s.HitRatio());
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }

  return 0;
}
