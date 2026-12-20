#include "pageforge/extendible_hash.h"

#include <algorithm>

namespace pageforge {

namespace {

// Bit number `n` (counting from 0) of key k. hash(k) = k.
int Bit(long long key, int n) {
  return static_cast<int>((static_cast<unsigned long long>(key) >> n) & 1ULL);
}

}  // namespace

ExtendibleHash::ExtendibleHash(BufferPool& pool) : pool_(pool) {
  // Start state: global depth 1, two buckets (pages 1 and 2), local depth 1.
  buckets_.push_back(Bucket{1, 1, {}});
  buckets_.push_back(Bucket{2, 1, {}});
  directory_ = {0, 1};  // entry 0 -> page 1, entry 1 -> page 2
}

// The low global_depth bits of the key pick the directory entry.
int ExtendibleHash::BucketFor(long long key) const {
  const unsigned long long mask = (1ULL << global_depth_) - 1;
  return directory_[static_cast<unsigned long long>(key) & mask];
}

void ExtendibleHash::Touch(PageId page, AccessKind kind) {
  log_.push_back(TraceEntry{page, kind});
  pool_.Access(page, kind);
}

bool ExtendibleHash::Contains(const Bucket& bucket, long long key) {
  return std::find(bucket.keys.begin(), bucket.keys.end(), key) !=
         bucket.keys.end();
}

// Get: R directory, R bucket.
bool ExtendibleHash::Get(long long key) {
  Touch(kDirectoryPage, AccessKind::kRead);
  const Bucket& bucket = buckets_[BucketFor(key)];
  Touch(bucket.page, AccessKind::kRead);
  const bool found = Contains(bucket, key);
  if (found) ++gets_found_;
  return found;
}

// Insert: R directory. If the key exists, W bucket and stop. If there is room,
// W bucket and stop. Otherwise split and retry from R directory.
void ExtendibleHash::Insert(long long key) {
  while (true) {
    Touch(kDirectoryPage, AccessKind::kRead);
    const int b = BucketFor(key);
    Bucket& bucket = buckets_[b];

    if (Contains(bucket, key)) {
      Touch(bucket.page, AccessKind::kWrite);
      return;
    }
    if (static_cast<int>(bucket.keys.size()) < kBucketSize) {
      bucket.keys.push_back(key);
      Touch(bucket.page, AccessKind::kWrite);
      return;
    }
    Split(b);  // bucket is full: split it, then try again
  }
}

// Delete: R directory. If found, W bucket and remove the key, otherwise R
// bucket. Buckets never merge and the directory never shrinks.
void ExtendibleHash::Delete(long long key) {
  Touch(kDirectoryPage, AccessKind::kRead);
  Bucket& bucket = buckets_[BucketFor(key)];
  auto it = std::find(bucket.keys.begin(), bucket.keys.end(), key);
  if (it != bucket.keys.end()) {
    bucket.keys.erase(it);
    Touch(bucket.page, AccessKind::kWrite);
  } else {
    Touch(bucket.page, AccessKind::kRead);
  }
}

// Split the full bucket buckets_[b] (brief, "Hash split").
void ExtendibleHash::Split(int b) {
  const int depth = buckets_[b].local_depth;  // the bit we split on

  // 1. If local depth == global depth, double the directory first: the new
  //    half is a copy of the old half.
  if (depth == global_depth_) {
    const std::vector<int> old_half = directory_;
    directory_.insert(directory_.end(), old_half.begin(), old_half.end());
    ++global_depth_;
    ++doublings_;
  }

  // 2. The new bucket takes the next page id.
  const int nb = static_cast<int>(buckets_.size());
  buckets_.push_back(Bucket{next_page_++, depth + 1, {}});
  Bucket& old_bucket = buckets_[b];   // take references after push_back
  Bucket& new_bucket = buckets_[nb];
  old_bucket.local_depth = depth + 1;

  // 3. Keys whose bit number `depth` is 1 move to the new bucket.
  std::vector<long long> stay;
  for (long long k : old_bucket.keys) {
    if (Bit(k, depth) == 1) {
      new_bucket.keys.push_back(k);
    } else {
      stay.push_back(k);
    }
  }
  old_bucket.keys = stay;

  // 4. Directory entries that pointed to the old bucket and have that bit set
  //    now point to the new bucket.
  for (std::size_t i = 0; i < directory_.size(); ++i) {
    if (directory_[i] == b && Bit(static_cast<long long>(i), depth) == 1) {
      directory_[i] = nb;
    }
  }
  ++splits_;

  // 5. Access: W old bucket, W new bucket, W directory, in that order.
  Touch(old_bucket.page, AccessKind::kWrite);
  Touch(new_bucket.page, AccessKind::kWrite);
  Touch(kDirectoryPage, AccessKind::kWrite);
}

}  // namespace pageforge
