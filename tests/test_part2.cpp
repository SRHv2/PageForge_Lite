// Part 2 tests: Clock, LRU-2 and ARC, each on its own and end to end on
// tiny.trace with 3 frames (brief, Table 5).

#include <list>
#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "pageforge/arc.h"
#include "pageforge/buffer_pool.h"
#include "pageforge/clock.h"
#include "pageforge/lru2.h"
#include "pageforge/policy_factory.h"
#include "pageforge/trace.h"

namespace {

using pageforge::AccessKind;
using pageforge::ArcPolicy;
using pageforge::BufferPool;
using pageforge::ClockPolicy;
using pageforge::Lru2Policy;
using pageforge::PageId;
using pageforge::PoolStats;

const std::string kTiny = std::string(PAGEFORGE_DATA_DIR) + "/tiny.trace";

void Reads(BufferPool& pool, const std::vector<PageId>& pages) {
  for (PageId p : pages) pool.Access(p, AccessKind::kRead);
}

PoolStats RunTrace(const std::string& path, std::size_t frames,
                   const std::string& policy_name) {
  auto policy = pageforge::MakePolicy(policy_name, frames);
  EXPECT_NE(policy, nullptr);
  BufferPool pool(frames, *policy);
  for (const auto& e : pageforge::ReadTraceFile(path)) pool.Access(e.page, e.kind);
  EXPECT_EQ(policy->Size(), pool.resident());
  return pool.stats();
}

// --- Clock ----------------------------------------------------------------

TEST(Clock, FillsFramesInOrderThenSweeps) {
  ClockPolicy clock(3);
  BufferPool pool(3, clock);
  Reads(pool, {1, 2, 3});          // frames 0,1,2 = 1,2,3, all bits 1, hand 0
  EXPECT_EQ(clock.hand(), 0u);
  pool.Access(4, AccessKind::kRead);
  // The sweep clears all three bits, comes back to frame 0 and evicts page 1.
  // Page 4 takes frame 0 and the hand moves to frame 1.
  EXPECT_EQ(clock.hand(), 1u);
  Reads(pool, {2, 3, 4});
  EXPECT_EQ(pool.stats().hits, 3);  // 1 was the victim
}

TEST(Clock, HitGivesSecondChance) {
  ClockPolicy clock(2);
  BufferPool pool(2, clock);
  Reads(pool, {1, 2, 3});  // evicts 1 (frame 0); 3 in frame 0, hand -> 1, bit(2)=0
  // Page 2's bit was cleared by the sweep; a hit sets it again.
  pool.Access(2, AccessKind::kRead);
  pool.Access(4, AccessKind::kRead);
  // Hand at frame 1 (page 2, bit 1): clear, advance; frame 0 (page 3, bit 1):
  // clear, advance; frame 1 (page 2, bit 0): victim. So 2 goes, 3 stays.
  pool.Access(3, AccessKind::kRead);
  EXPECT_EQ(pool.stats().hits, 2);
}

// --- LRU-2 ----------------------------------------------------------------

TEST(Lru2, PagesWithOneAccessGoFirstByEarliestAccess) {
  Lru2Policy lru2;
  lru2.RecordAccess(1);  // t0
  lru2.RecordAccess(2);  // t1
  lru2.RecordAccess(1);  // t2: page 1 now has two accesses
  lru2.RecordAccess(3);  // t3
  // 2 and 3 have one access each; 2's is earlier.
  EXPECT_EQ(lru2.Evict(), 2);
  lru2.Remove(2);
  EXPECT_EQ(lru2.Evict(), 3);
}

TEST(Lru2, OldestSecondMostRecentAccessGoes) {
  Lru2Policy lru2;
  lru2.RecordAccess(1);  // t0
  lru2.RecordAccess(2);  // t1
  lru2.RecordAccess(2);  // t2  page 2: (1, 2)
  lru2.RecordAccess(1);  // t3  page 1: (0, 3)
  lru2.RecordAccess(1);  // t4  page 1: (3, 4)
  // Second most recent: page 2 -> t1, page 1 -> t3. Page 2 goes, even though
  // plain LRU would pick it too; now make LRU disagree:
  EXPECT_EQ(lru2.Evict(), 2);
  lru2.RecordAccess(2);  // t5  page 2: (2, 5)
  // Page 1 was touched at t4, page 2 at t5, so LRU would evict 1. LRU-2
  // compares t3 (page 1) with t2 (page 2) and evicts 2.
  EXPECT_EQ(lru2.Evict(), 2);
}

TEST(Lru2, HistoryIsDeletedOnEviction) {
  Lru2Policy lru2;
  lru2.RecordAccess(1);
  lru2.RecordAccess(1);  // page 1 has two accesses
  lru2.RecordAccess(2);
  lru2.Remove(1);
  lru2.RecordAccess(1);  // reloaded: only one access again
  lru2.RecordAccess(2);  // page 2 now has two
  EXPECT_EQ(lru2.Evict(), 1);
}

// --- ARC ------------------------------------------------------------------

std::vector<PageId> V(const std::list<PageId>& l) { return {l.begin(), l.end()}; }

TEST(Arc, HitInT1MovesToT2) {
  ArcPolicy arc(3);
  BufferPool pool(3, arc);
  Reads(pool, {1, 2, 1});
  EXPECT_EQ(V(arc.t1()), (std::vector<PageId>{2}));
  EXPECT_EQ(V(arc.t2()), (std::vector<PageId>{1}));
}

TEST(Arc, DropsT1LruWhenT1IsFullAndB1Empty) {
  ArcPolicy arc(2);
  BufferPool pool(2, arc);
  Reads(pool, {1, 2, 3});  // |T1| == c and B1 empty: 1 is dropped, no ghost
  EXPECT_EQ(V(arc.t1()), (std::vector<PageId>{2, 3}));
  EXPECT_TRUE(arc.b1().empty());
  EXPECT_EQ(pool.stats().evictions, 1);  // the drop still counts
}

TEST(Arc, GhostHitsAdaptP) {
  ArcPolicy arc(3);
  BufferPool pool(3, arc);
  Reads(pool, {1, 2, 3, 1, 4});  // 2 goes to B1
  EXPECT_EQ(V(arc.b1()), (std::vector<PageId>{2}));
  EXPECT_DOUBLE_EQ(arc.p(), 0.0);
  pool.Access(2, AccessKind::kRead);  // B1 hit: p += max(0/1, 1) = 1
  EXPECT_DOUBLE_EQ(arc.p(), 1.0);
  EXPECT_EQ(V(arc.t2()), (std::vector<PageId>{1, 2}));
  pool.Access(5, AccessKind::kRead);  // |T1| = 1 is not > p: T2's LRU (1) -> B2
  EXPECT_EQ(V(arc.b2()), (std::vector<PageId>{1}));
  pool.Access(1, AccessKind::kRead);  // B2 hit: p -= max(1/1, 1) = 1 -> 0
  EXPECT_DOUBLE_EQ(arc.p(), 0.0);
}

TEST(Arc, TinyTraceListStates) {
  // Spot checks against the hand-drawn walkthrough (docs/arc_tiny_walkthrough.md).
  ArcPolicy arc(3);
  BufferPool pool(3, arc);
  const auto trace = pageforge::ReadTraceFile(kTiny);
  for (std::size_t t = 0; t < trace.size(); ++t) {
    pool.Access(trace[t].page, trace[t].kind);
    if (t == 10) {  // after 4W
      EXPECT_EQ(V(arc.t1()), (std::vector<PageId>{5}));
      EXPECT_EQ(V(arc.t2()), (std::vector<PageId>{3, 4}));
      EXPECT_TRUE(arc.b1().empty());
      EXPECT_EQ(V(arc.b2()), (std::vector<PageId>{1, 2}));
      EXPECT_DOUBLE_EQ(arc.p(), 2.0);
    }
  }
  EXPECT_TRUE(arc.t1().empty());
  EXPECT_EQ(V(arc.t2()), (std::vector<PageId>{2, 3, 1}));
  EXPECT_EQ(V(arc.b1()), (std::vector<PageId>{7, 4, 5}));
  EXPECT_TRUE(arc.b2().empty());
}

// --- End to end: tiny.trace with 3 frames (brief, Table 5) -----------------

struct Expected {
  const char* policy;
  long long hits, misses, evictions, writebacks;
};

class TinyTable5 : public ::testing::TestWithParam<Expected> {};

TEST_P(TinyTable5, Matches) {
  const Expected& e = GetParam();
  const PoolStats s = RunTrace(kTiny, 3, e.policy);
  EXPECT_EQ(s.hits, e.hits);
  EXPECT_EQ(s.misses, e.misses);
  EXPECT_EQ(s.evictions, e.evictions);
  EXPECT_EQ(s.writebacks, e.writebacks);
}

INSTANTIATE_TEST_SUITE_P(AllPolicies, TinyTable5,
                         ::testing::Values(Expected{"lru", 4, 20, 17, 4},
                                           Expected{"clock", 3, 21, 18, 4},
                                           Expected{"lru2", 9, 15, 12, 3},
                                           Expected{"arc", 6, 18, 15, 4}),
                         [](const auto& info) { return std::string(info.param.policy); });

// Every policy keeps its tracked set in step with the pool on the big traces.
TEST(AllPolicies, SizeTracksPoolOnLargeTraces) {
  for (const char* t : {"zipf_reads", "scan_pollution", "mixed"}) {
    for (std::size_t frames : {32u, 128u}) {
      for (const char* p : {"lru", "clock", "lru2", "arc"}) {
        const PoolStats s =
            RunTrace(std::string(PAGEFORGE_DATA_DIR) + "/" + t + ".trace", frames, p);
        EXPECT_EQ(s.misses - s.evictions, static_cast<long long>(frames))
            << t << " " << frames << " " << p;
      }
    }
  }
}

TEST(Factory, UnknownPolicyIsNull) {
  EXPECT_EQ(pageforge::MakePolicy("fifo", 3), nullptr);
  EXPECT_FALSE(pageforge::IsKnownPolicy("fifo"));
}

}  // namespace
