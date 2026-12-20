// Part 3 tests: the extendible hash index (brief, Section 3, Table 3).

#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/extendible_hash.h"
#include "pageforge/lru.h"
#include "pageforge/ops.h"
#include "pageforge/trace.h"

namespace {

using pageforge::AccessKind;
using pageforge::BufferPool;
using pageforge::ExtendibleHash;
using pageforge::LruPolicy;
using pageforge::TraceEntry;

const std::string kData = PAGEFORGE_DATA_DIR;

// Runs idx_tiny_hash.ops on a fresh index.
void RunTinyOps(ExtendibleHash& index) {
  for (const auto& op : pageforge::ReadOpsFile(kData + "/idx_tiny_hash.ops")) {
    if (op.type == 'I') index.Insert(op.key);
    if (op.type == 'G') index.Get(op.key);
    if (op.type == 'D') index.Delete(op.key);
  }
}

TEST(ExtendibleHash, StartState) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  ExtendibleHash index(pool);
  EXPECT_EQ(index.global_depth(), 1);
  EXPECT_EQ(index.buckets(), 2);
  EXPECT_EQ(index.accesses(), 0);  // creating the start pages is not counted
}

TEST(ExtendibleHash, GetAndInsertAccesses) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  ExtendibleHash index(pool);
  index.Insert(6);                  // 6 is even -> bucket on page 1
  EXPECT_TRUE(index.Get(6));
  EXPECT_FALSE(index.Get(7));       // 7 is odd -> bucket on page 2
  std::vector<TraceEntry> want = {{0, AccessKind::kRead}, {1, AccessKind::kWrite},
                                  {0, AccessKind::kRead}, {1, AccessKind::kRead},
                                  {0, AccessKind::kRead}, {2, AccessKind::kRead}};
  ASSERT_EQ(index.log().size(), want.size());
  for (std::size_t i = 0; i < want.size(); ++i) {
    EXPECT_EQ(index.log()[i].page, want[i].page);
    EXPECT_EQ(index.log()[i].kind, want[i].kind);
  }
  EXPECT_EQ(index.gets_found(), 1);
}

TEST(ExtendibleHash, DuplicateInsertWritesBucketOnly) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  ExtendibleHash index(pool);
  for (int i = 0; i < 5; ++i) index.Insert(2);  // same key 5 times: no split
  EXPECT_EQ(index.splits(), 0);
  EXPECT_EQ(index.accesses(), 10);
}

TEST(ExtendibleHash, DeleteFoundAndMissing) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  ExtendibleHash index(pool);
  index.Insert(4);
  index.Delete(4);  // found:   R dir, W bucket
  index.Delete(4);  // missing: R dir, R bucket
  EXPECT_EQ(index.log()[3].kind, AccessKind::kWrite);
  EXPECT_EQ(index.log()[5].kind, AccessKind::kRead);
  EXPECT_FALSE(index.Get(4));
}

TEST(ExtendibleHash, SplitWithoutDoubling) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  ExtendibleHash index(pool);
  // Keys 1,3,5,7 fill page 2 (odd keys). 9 forces a split with doubling.
  for (long long k : {1, 3, 5, 7, 9}) index.Insert(k);
  EXPECT_EQ(index.global_depth(), 2);
  EXPECT_EQ(index.doublings(), 1);
  // Page 1 (even keys) still has local depth 1 < 2: four even keys then a
  // fifth splits it WITHOUT doubling the directory again.
  for (long long k : {0, 2, 4, 6, 8}) index.Insert(k);
  EXPECT_EQ(index.global_depth(), 2);
  EXPECT_EQ(index.doublings(), 1);
  EXPECT_EQ(index.splits(), 2);
  EXPECT_EQ(index.buckets(), 4);
  for (long long k : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}) EXPECT_TRUE(index.Get(k));
}

// Brief, Section 4: the structure line must be hash,3,4,2,2,1,30.
TEST(ExtendibleHash, TinyStructureLine) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  ExtendibleHash index(pool);
  RunTinyOps(index);
  EXPECT_EQ(index.global_depth(), 3);
  EXPECT_EQ(index.buckets(), 4);
  EXPECT_EQ(index.splits(), 2);
  EXPECT_EQ(index.doublings(), 2);
  EXPECT_EQ(index.gets_found(), 1);
  EXPECT_EQ(index.accesses(), 30);
}

// The --dump sequence must match expected/idx_tiny_hash_page_accesses.txt.
// That file has the same "<page> <R|W>" format as a trace, so we read it with
// the trace reader.
TEST(ExtendibleHash, TinyDumpMatchesExpectedFile) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  ExtendibleHash index(pool);
  RunTinyOps(index);
  const auto want =
      pageforge::ReadTraceFile(std::string(PAGEFORGE_EXPECTED_DIR) + "/idx_tiny_hash_page_accesses.txt");
  ASSERT_EQ(index.log().size(), want.size());
  for (std::size_t i = 0; i < want.size(); ++i) {
    EXPECT_EQ(index.log()[i].page, want[i].page) << "access " << i;
    EXPECT_EQ(index.log()[i].kind, want[i].kind) << "access " << i;
  }
}

// Every page touch goes through the buffer pool exactly once.
TEST(ExtendibleHash, EveryAccessGoesThroughThePool) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  ExtendibleHash index(pool);
  RunTinyOps(index);
  EXPECT_EQ(pool.stats().hits + pool.stats().misses, index.accesses());
}

}  // namespace
