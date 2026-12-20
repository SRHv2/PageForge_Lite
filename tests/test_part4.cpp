// Part 4 tests: the B+tree index (brief, Section 3, Table 3).

#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "pageforge/bplus_tree.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/lru.h"
#include "pageforge/ops.h"
#include "pageforge/trace.h"

namespace {

using pageforge::AccessKind;
using pageforge::BPlusTree;
using pageforge::BufferPool;
using pageforge::LruPolicy;
using pageforge::TraceEntry;

const std::string kData = PAGEFORGE_DATA_DIR;

void RunOps(BPlusTree& index, const std::string& file) {
  for (const auto& op : pageforge::ReadOpsFile(kData + "/" + file)) {
    if (op.type == 'I') index.Insert(op.key);
    if (op.type == 'G') index.Get(op.key);
    if (op.type == 'D') index.Delete(op.key);
    if (op.type == 'S') index.RangeScan(op.key, op.hi);
  }
}

void ExpectLog(const BPlusTree& index, const std::vector<TraceEntry>& want) {
  ASSERT_EQ(index.log().size(), want.size());
  for (std::size_t i = 0; i < want.size(); ++i) {
    EXPECT_EQ(index.log()[i].page, want[i].page) << "access " << i;
    EXPECT_EQ(index.log()[i].kind, want[i].kind) << "access " << i;
  }
}

constexpr AccessKind R = AccessKind::kRead;
constexpr AccessKind W = AccessKind::kWrite;

TEST(BPlusTree, StartState) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  BPlusTree index(pool);
  EXPECT_EQ(index.height(), 1);  // only a root leaf
  EXPECT_EQ(index.nodes(), 1);
  EXPECT_EQ(index.accesses(), 0);  // creating the root page is not counted
  EXPECT_FALSE(index.Get(5));
  ExpectLog(index, {{1, R}});
}

TEST(BPlusTree, DuplicateInsertWritesLeafOnly) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  BPlusTree index(pool);
  for (int i = 0; i < 6; ++i) index.Insert(7);  // same key: never splits
  EXPECT_EQ(index.leaf_splits(), 0);
  EXPECT_EQ(index.nodes(), 1);
  EXPECT_EQ(index.accesses(), 6);
}

// The 5th key splits the root leaf: left keeps 1,2,3; the new leaf (page 2)
// takes 4,5; then a new root (page 3) with separator 4.
TEST(BPlusTree, FirstLeafSplitMakesNewRoot) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  BPlusTree index(pool);
  for (long long k : {1, 2, 3, 4, 5}) index.Insert(k);
  EXPECT_EQ(index.height(), 2);
  EXPECT_EQ(index.nodes(), 3);
  EXPECT_EQ(index.leaf_splits(), 1);
  EXPECT_EQ(index.internal_splits(), 0);
  ExpectLog(index, {{1, W}, {1, W}, {1, W}, {1, W}, {1, W}, {2, W}, {3, W}});

  // Separator 4 goes right (count keys <= k): 3 -> page 1, 4 -> page 2.
  index.Get(3);
  index.Get(4);
  const auto& log = index.log();
  EXPECT_EQ(log[log.size() - 3].page, 1);
  EXPECT_EQ(log[log.size() - 1].page, 2);
}

TEST(BPlusTree, InsertOutOfOrderKeepsKeysFindable) {
  LruPolicy lru;
  BufferPool pool(16, lru);
  BPlusTree index(pool);
  const std::vector<long long> keys = {50, 10, 90, 30, 70, 20, 80, 40, 60, 0,
                                       55, 15, 85, 35, 75, 25, 65, 45, 5, 95};
  for (long long k : keys) index.Insert(k);
  for (long long k : keys) EXPECT_TRUE(index.Get(k)) << k;
  EXPECT_FALSE(index.Get(1));
  EXPECT_FALSE(index.Get(100));
  EXPECT_EQ(index.RangeScan(0, 95), 20);
  EXPECT_EQ(index.RangeScan(12, 52), 8);  // 15,20,25,30,35,40,45,50
}

TEST(BPlusTree, DeleteIsLazy) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  BPlusTree index(pool);
  for (long long k : {1, 2, 3, 4, 5, 6}) index.Insert(k);
  const int nodes_before = index.nodes();
  for (long long k : {4, 5, 6}) index.Delete(k);  // empties the right leaf
  EXPECT_EQ(index.nodes(), nodes_before);         // no merging
  EXPECT_FALSE(index.Get(5));
  EXPECT_TRUE(index.Get(3));
  // Missing -> R root (page 3), R leaf (page 2).
  const auto before = index.accesses();
  index.Delete(4);
  EXPECT_EQ(index.accesses(), before + 2);
  EXPECT_EQ(index.log()[before].page, 3);
  EXPECT_EQ(index.log().back().page, 2);
  EXPECT_EQ(index.log().back().kind, R);
  // Found -> W leaf.
  index.Insert(4);
  index.Delete(4);
  EXPECT_EQ(index.log().back().kind, W);
}

TEST(BPlusTree, RangeScanFollowsLeafLinks) {
  LruPolicy lru;
  BufferPool pool(8, lru);
  BPlusTree index(pool);
  for (long long k = 1; k <= 8; ++k) index.Insert(k);
  // Leaves: page 1 [1,2,3], page 2 [4,5,6], page 4 [7,8]. Root is page 3.
  const auto before = index.log().size();
  EXPECT_EQ(index.RangeScan(2, 7), 6);
  EXPECT_EQ(index.range_keys(), 6);
  std::vector<TraceEntry> tail(index.log().begin() + before, index.log().end());
  const std::vector<TraceEntry> want = {{3, R}, {1, R}, {2, R}, {4, R}};
  ASSERT_EQ(tail.size(), want.size());
  for (std::size_t i = 0; i < want.size(); ++i) {
    EXPECT_EQ(tail[i].page, want[i].page);
    EXPECT_EQ(tail[i].kind, want[i].kind);
  }
}

// Brief, Section 4: the structure line must be btree,3,9,5,1,1,8,56.
TEST(BPlusTree, TinyStructureLine) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  BPlusTree index(pool);
  RunOps(index, "idx_tiny_btree.ops");
  EXPECT_EQ(index.height(), 3);
  EXPECT_EQ(index.nodes(), 9);
  EXPECT_EQ(index.leaf_splits(), 5);
  EXPECT_EQ(index.internal_splits(), 1);
  EXPECT_EQ(index.gets_found(), 1);
  EXPECT_EQ(index.range_keys(), 8);
  EXPECT_EQ(index.accesses(), 56);
}

// The --dump sequence must match expected/idx_tiny_btree_page_accesses.txt.
TEST(BPlusTree, TinyDumpMatchesExpectedFile) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  BPlusTree index(pool);
  RunOps(index, "idx_tiny_btree.ops");
  ExpectLog(index, pageforge::ReadTraceFile(
                       std::string(PAGEFORGE_EXPECTED_DIR) + "/idx_tiny_btree_page_accesses.txt"));
}

TEST(BPlusTree, EveryAccessGoesThroughThePool) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  BPlusTree index(pool);
  RunOps(index, "idx_tiny_btree.ops");
  EXPECT_EQ(pool.stats().hits + pool.stats().misses, index.accesses());
}

}  // namespace
