// index_sim: runs an operations file on one index, through the buffer pool
// (brief, Section 2, "Index simulator").
//
//   ./index_sim <ops_file> <hash|btree> <frames> <policy> [--dump]
//
// Prints two lines: the structure line, then the usual buffer pool line.
//   hash,<global_depth>,<buckets>,<splits>,<doublings>,<gets_found>,<accesses>
//   btree,<height>,<nodes>,<leaf_splits>,<internal_splits>,<gets_found>,
//         <range_keys>,<accesses>
//   <policy>,<frames>,<hits>,<misses>,<evictions>,<writebacks>,<hit_ratio>
// With --dump it first prints every page access as "<page_id> <R|W>".

#include <cstdio>
#include <exception>
#include <stdexcept>
#include <string>
#include <vector>

#include "pageforge/bplus_tree.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/extendible_hash.h"
#include "pageforge/ops.h"
#include "pageforge/policy_factory.h"

namespace {

int Usage(const char* prog) {
  std::fprintf(stderr,
               "usage: %s <ops_file> <hash|btree> <frames> <policy> [--dump]\n"
               "  policy = lru | clock | lru2 | arc\n",
               prog);
  return 2;
}

void PrintDump(const std::vector<pageforge::TraceEntry>& log) {
  for (const auto& a : log) {
    std::printf("%lld %c\n", a.page, pageforge::AccessKindChar(a.kind));
  }
}

// Parses a strictly positive frame count. Returns 0 on failure.
std::size_t ParseFrames(const std::string& text) {
  try {
    const long long value = std::stoll(text);
    return value > 0 ? static_cast<std::size_t>(value) : 0;
  } catch (const std::exception&) {
    return 0;
  }
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 5 && argc != 6) return Usage(argv[0]);

  const std::string ops_path = argv[1];
  const std::string index_name = argv[2];
  const std::size_t frames = ParseFrames(argv[3]);
  const std::string policy_name = argv[4];
  const bool dump = (argc == 6 && std::string(argv[5]) == "--dump");

  if (argc == 6 && !dump) return Usage(argv[0]);
  if (frames == 0) {
    std::fprintf(stderr, "error: <frames> must be a positive integer\n");
    return 2;
  }
  if (!pageforge::IsKnownPolicy(policy_name)) {
    std::fprintf(stderr, "error: unknown policy \"%s\"\n", policy_name.c_str());
    return 2;
  }
  if (index_name != "hash" && index_name != "btree") return Usage(argv[0]);

  try {
    const auto ops = pageforge::ReadOpsFile(ops_path);
    auto policy = pageforge::MakePolicy(policy_name, frames);
    pageforge::BufferPool pool(frames, *policy);

    if (index_name == "hash") {
      pageforge::ExtendibleHash index(pool);
      for (const auto& op : ops) {
        switch (op.type) {
          case 'I': index.Insert(op.key); break;
          case 'G': index.Get(op.key); break;
          case 'D': index.Delete(op.key); break;
          default:
            throw std::runtime_error(
                "range scan is not supported by the hash index");
        }
      }
      if (dump) PrintDump(index.log());
      std::printf("hash,%d,%d,%d,%d,%d,%lld\n", index.global_depth(),
                  index.buckets(), index.splits(), index.doublings(),
                  index.gets_found(), index.accesses());
    } else {
      pageforge::BPlusTree index(pool);
      for (const auto& op : ops) {
        switch (op.type) {
          case 'I': index.Insert(op.key); break;
          case 'G': index.Get(op.key); break;
          case 'D': index.Delete(op.key); break;
          case 'S': index.RangeScan(op.key, op.hi); break;
          default: throw std::runtime_error("unknown operation");
        }
      }
      if (dump) PrintDump(index.log());
      std::printf("btree,%d,%d,%d,%d,%d,%lld,%lld\n", index.height(),
                  index.nodes(), index.leaf_splits(), index.internal_splits(),
                  index.gets_found(), index.range_keys(), index.accesses());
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
