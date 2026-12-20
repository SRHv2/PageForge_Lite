#ifndef PAGEFORGE_EXTENDIBLE_HASH_H
#define PAGEFORGE_EXTENDIBLE_HASH_H

#include <vector>

#include "pageforge/buffer_pool.h"
#include "pageforge/trace.h"
#include "pageforge/types.h"

namespace pageforge {

// Extendible hash index (brief, Section 3, Table 3).
//
//   * The directory is page 0. Every bucket is one page and holds 4 keys.
//   * hash(k) = k; the low `global_depth` bits of k pick the directory entry.
//   * Start: global depth 1, buckets on pages 1 and 2 with local depth 1, the
//     next new page id is 3. Creating these starting pages is not counted.
//
// The real keys live in ordinary C++ vectors. Each time an operation "touches"
// a page we send one R or W access to the buffer pool, so the pool decides
// which pages count as resident. Every access is also appended to `log()`,
// which is exactly what `index_sim --dump` prints.
class ExtendibleHash {
 public:
  static constexpr int kBucketSize = 4;

  explicit ExtendibleHash(BufferPool& pool);

  void Insert(long long key);
  bool Get(long long key);  // true if found
  void Delete(long long key);

  // Numbers for the structure line:
  //   hash,<global_depth>,<buckets>,<splits>,<doublings>,<gets_found>,<accesses>
  int global_depth() const { return global_depth_; }
  int buckets() const { return static_cast<int>(buckets_.size()); }
  int splits() const { return splits_; }
  int doublings() const { return doublings_; }
  int gets_found() const { return gets_found_; }
  long long accesses() const { return static_cast<long long>(log_.size()); }

  // Every page access made so far, in order.
  const std::vector<TraceEntry>& log() const { return log_; }

 private:
  struct Bucket {
    PageId page;
    int local_depth;
    std::vector<long long> keys;
  };

  static constexpr PageId kDirectoryPage = 0;

  int BucketFor(long long key) const;   // index into buckets_
  void Split(int b);                    // split bucket buckets_[b]
  void Touch(PageId page, AccessKind kind);
  static bool Contains(const Bucket& bucket, long long key);

  BufferPool& pool_;
  int global_depth_ = 1;
  std::vector<int> directory_;    // directory entry -> index into buckets_
  std::vector<Bucket> buckets_;
  PageId next_page_ = 3;

  int splits_ = 0;
  int doublings_ = 0;
  int gets_found_ = 0;
  std::vector<TraceEntry> log_;
};

}  // namespace pageforge

#endif  // PAGEFORGE_EXTENDIBLE_HASH_H
