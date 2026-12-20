#ifndef PAGEFORGE_BPLUS_TREE_H
#define PAGEFORGE_BPLUS_TREE_H

#include <vector>

#include "pageforge/buffer_pool.h"
#include "pageforge/trace.h"
#include "pageforge/types.h"

namespace pageforge {

// B+tree index (brief, Section 3, Table 3).
//
//   * Every node (leaf or internal) is one page and holds at most 4 keys.
//   * A child is chosen by counting the node's keys that are <= k.
//   * Start: the root is an empty leaf on page 1; the next new page id is 2.
//     Creating the starting page is not counted.
//   * Leaves are linked left to right by a next-leaf pointer (range scans).
//   * Delete is lazy: no borrowing or merging.
//
// As in ExtendibleHash, the real keys live in ordinary C++ vectors. Each time
// an operation touches a node we send one R or W access to the buffer pool and
// append it to `log()`, which is what `index_sim --dump` prints.
class BPlusTree {
 public:
  static constexpr int kMaxKeys = 4;

  explicit BPlusTree(BufferPool& pool);

  void Insert(long long key);
  bool Get(long long key);                       // true if found
  void Delete(long long key);
  long long RangeScan(long long lo, long long hi);  // keys in [lo, hi]

  // Numbers for the structure line:
  //   btree,<height>,<nodes>,<leaf_splits>,<internal_splits>,<gets_found>,
  //   <range_keys>,<accesses>
  int height() const { return height_; }
  int nodes() const { return static_cast<int>(nodes_.size()); }
  int leaf_splits() const { return leaf_splits_; }
  int internal_splits() const { return internal_splits_; }
  int gets_found() const { return gets_found_; }
  long long range_keys() const { return range_keys_; }
  long long accesses() const { return static_cast<long long>(log_.size()); }

  // Every page access made so far, in order.
  const std::vector<TraceEntry>& log() const { return log_; }

 private:
  struct Node {
    PageId page;
    bool leaf;
    std::vector<long long> keys;   // sorted
    std::vector<int> children;     // internal only: keys.size() + 1 entries
    int next = -1;                 // leaf only: index of the next leaf, or -1
  };

  int NewNode(bool leaf);  // takes the next page id; returns index in nodes_
  static int ChildSlot(const Node& node, long long key);  // # keys <= key

  // Walks from the root to the leaf for `key`, reading (R) every internal node
  // on the way. Returns the path of node indices, root first, leaf last. The
  // leaf itself is not touched: the caller decides R or W.
  std::vector<int> Descend(long long key);

  void SplitLeaf(const std::vector<int>& path);
  // Inserts separator `sep` with right child `right` into the parent of
  // path[level], splitting upward as needed (brief, "B+tree internal step").
  void InsertIntoParent(const std::vector<int>& path, int level, long long sep,
                        int right);

  void Touch(int node, AccessKind kind);

  BufferPool& pool_;
  std::vector<Node> nodes_;
  int root_ = 0;
  PageId next_page_ = 2;

  int height_ = 1;
  int leaf_splits_ = 0;
  int internal_splits_ = 0;
  int gets_found_ = 0;
  long long range_keys_ = 0;
  std::vector<TraceEntry> log_;
};

}  // namespace pageforge

#endif  // PAGEFORGE_BPLUS_TREE_H
