// Part 1 tests: trace reader, LRU policy, buffer-pool counting, and the
// end-to-end tiny.trace result (brief, Table 5).

#include <sstream>
#include <vector>

#include "gtest/gtest.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/lru.h"
#include "pageforge/trace.h"

namespace {

using pageforge::AccessKind;
using pageforge::BufferPool;
using pageforge::LruPolicy;
using pageforge::PageId;
using pageforge::ReadTrace;
using pageforge::TraceEntry;

// --- Trace reader ---------------------------------------------------------

TEST(TraceReader, SkipsCommentsAndBlankLines) {
  std::istringstream in(
      "# a comment\n"
      "\n"
      "   \t \n"
      "1 R\n"
      "   # indented comment\n"
      "2 W\n");
  const auto entries = ReadTrace(in);
  ASSERT_EQ(entries.size(), 2u);
  EXPECT_EQ(entries[0].page, 1);
  EXPECT_EQ(entries[0].kind, AccessKind::kRead);
  EXPECT_EQ(entries[1].page, 2);
  EXPECT_EQ(entries[1].kind, AccessKind::kWrite);
}

TEST(TraceReader, RejectsBadAccessKind) {
  std::istringstream in("1 X\n");
  EXPECT_THROW(ReadTrace(in), std::runtime_error);
}

TEST(TraceReader, RejectsMissingKind) {
  std::istringstream in("42\n");
  EXPECT_THROW(ReadTrace(in), std::runtime_error);
}

// --- LRU policy in isolation ---------------------------------------------

TEST(LruPolicy, EvictsLeastRecentlyUsed) {
  LruPolicy lru;
  lru.RecordAccess(1);  // order: 1
  lru.RecordAccess(2);  // order: 1 2
  lru.RecordAccess(3);  // order: 1 2 3
  EXPECT_EQ(lru.Size(), 3u);
  EXPECT_EQ(lru.Evict(), 1);  // 1 is least recent

  lru.RecordAccess(1);        // touch 1 -> order: 2 3 1
  EXPECT_EQ(lru.Evict(), 2);  // now 2 is least recent
}

TEST(LruPolicy, RemoveForgetsPage) {
  LruPolicy lru;
  lru.RecordAccess(1);
  lru.RecordAccess(2);
  lru.Remove(1);
  EXPECT_EQ(lru.Size(), 1u);
  EXPECT_EQ(lru.Evict(), 2);
  lru.Remove(999);  // forgetting an untracked page is a no-op
  EXPECT_EQ(lru.Size(), 1u);
}

// --- Buffer-pool counting rules -------------------------------------------

TEST(BufferPool, CountsWritebackOnlyForDirtyVictim) {
  LruPolicy lru;
  BufferPool pool(2, lru);
  pool.Access(1, AccessKind::kWrite);  // miss, load, dirty
  pool.Access(2, AccessKind::kRead);   // miss, load (pool now full)
  pool.Access(3, AccessKind::kRead);   // miss, evict 1 (dirty) -> writeback

  const auto& s = pool.stats();
  EXPECT_EQ(s.misses, 3);
  EXPECT_EQ(s.evictions, 1);
  EXPECT_EQ(s.writebacks, 1);
}

TEST(BufferPool, WriteOnHitMarksDirty) {
  LruPolicy lru;
  BufferPool pool(2, lru);
  pool.Access(1, AccessKind::kRead);   // miss, load clean
  pool.Access(2, AccessKind::kRead);   // miss, load
  pool.Access(1, AccessKind::kWrite);  // hit on 1, now dirty
  pool.Access(3, AccessKind::kRead);   // miss, evict 2 (clean), no writeback
  pool.Access(1, AccessKind::kRead);   // hit, keeps 1 resident
  pool.Access(4, AccessKind::kRead);   // miss, evict 3 (clean)
  pool.Access(5, AccessKind::kRead);   // miss, evict 1 (dirty) -> writeback

  const auto& s = pool.stats();
  EXPECT_EQ(s.writebacks, 1);
}

TEST(BufferPool, ResidentPagesAtEndAreNotFlushed) {
  LruPolicy lru;
  BufferPool pool(3, lru);
  pool.Access(1, AccessKind::kWrite);
  pool.Access(2, AccessKind::kWrite);
  // Both dirty and still resident at the end: no write-backs counted.
  EXPECT_EQ(pool.stats().writebacks, 0);
  EXPECT_EQ(pool.stats().evictions, 0);
}

TEST(BufferPool, FramesMustBePositive) {
  LruPolicy lru;
  EXPECT_THROW(BufferPool(0, lru), std::invalid_argument);
}

// --- End-to-end: tiny.trace with 3 frames, LRU (brief, Table 5) -----------

TEST(TinyTrace, LruMatchesTable5) {
  // The tiny trace from the brief, in order.
  const std::vector<TraceEntry> trace = {
      {1, AccessKind::kRead},  {2, AccessKind::kRead},  {3, AccessKind::kWrite},
      {1, AccessKind::kRead},  {4, AccessKind::kRead},  {2, AccessKind::kRead},
      {5, AccessKind::kWrite}, {1, AccessKind::kRead},  {2, AccessKind::kRead},
      {3, AccessKind::kRead},  {4, AccessKind::kWrite}, {5, AccessKind::kRead},
      {1, AccessKind::kRead},  {6, AccessKind::kRead},  {2, AccessKind::kRead},
      {1, AccessKind::kWrite}, {3, AccessKind::kRead},  {7, AccessKind::kRead},
      {1, AccessKind::kRead},  {2, AccessKind::kRead},  {3, AccessKind::kRead},
      {4, AccessKind::kRead},  {5, AccessKind::kRead},  {1, AccessKind::kRead},
  };
  ASSERT_EQ(trace.size(), 24u);

  LruPolicy lru;
  BufferPool pool(3, lru);
  for (const auto& e : trace) pool.Access(e.page, e.kind);

  const auto& s = pool.stats();
  EXPECT_EQ(s.hits, 4);
  EXPECT_EQ(s.misses, 20);
  EXPECT_EQ(s.evictions, 17);
  EXPECT_EQ(s.writebacks, 4);
  EXPECT_NEAR(s.HitRatio(), 0.1667, 1e-4);
}

}  // namespace
