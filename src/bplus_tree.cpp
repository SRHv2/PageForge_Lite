#include "pageforge/bplus_tree.h"

#include <algorithm>

namespace pageforge {

BPlusTree::BPlusTree(BufferPool& pool) : pool_(pool) {
  // Start state: the root is an empty leaf on page 1; the next page id is 2.
  nodes_.push_back(Node{1, true, {}, {}, -1});
  root_ = 0;
}

int BPlusTree::NewNode(bool leaf) {
  nodes_.push_back(Node{next_page_++, leaf, {}, {}, -1});
  return static_cast<int>(nodes_.size()) - 1;
}

// A child is chosen by counting keys less than or equal to k.
int BPlusTree::ChildSlot(const Node& node, long long key) {
  return static_cast<int>(
      std::upper_bound(node.keys.begin(), node.keys.end(), key) -
      node.keys.begin());
}

void BPlusTree::Touch(int node, AccessKind kind) {
  const PageId page = nodes_[node].page;
  log_.push_back(TraceEntry{page, kind});
  pool_.Access(page, kind);
}

std::vector<int> BPlusTree::Descend(long long key) {
  std::vector<int> path;
  int cur = root_;
  while (!nodes_[cur].leaf) {
    Touch(cur, AccessKind::kRead);
    path.push_back(cur);
    cur = nodes_[cur].children[ChildSlot(nodes_[cur], key)];
  }
  path.push_back(cur);
  return path;
}

// Get: R every node from the root down to the leaf.
bool BPlusTree::Get(long long key) {
  const int leaf = Descend(key).back();
  Touch(leaf, AccessKind::kRead);
  const auto& keys = nodes_[leaf].keys;
  const bool found = std::binary_search(keys.begin(), keys.end(), key);
  if (found) ++gets_found_;
  return found;
}

// Insert: R each internal node on the path, W the leaf. If the key exists,
// stop. If the leaf now has 5 keys, split.
void BPlusTree::Insert(long long key) {
  const std::vector<int> path = Descend(key);
  const int leaf = path.back();
  auto& keys = nodes_[leaf].keys;
  auto it = std::lower_bound(keys.begin(), keys.end(), key);
  const bool exists = (it != keys.end() && *it == key);
  if (!exists) keys.insert(it, key);
  Touch(leaf, AccessKind::kWrite);
  if (exists) return;
  if (static_cast<int>(nodes_[leaf].keys.size()) > kMaxKeys) SplitLeaf(path);
}

// Delete: R each internal node, then W the leaf if the key is found (and
// remove it), otherwise R the leaf. No borrowing or merging.
void BPlusTree::Delete(long long key) {
  const int leaf = Descend(key).back();
  auto& keys = nodes_[leaf].keys;
  auto it = std::lower_bound(keys.begin(), keys.end(), key);
  if (it != keys.end() && *it == key) {
    keys.erase(it);
    Touch(leaf, AccessKind::kWrite);
  } else {
    Touch(leaf, AccessKind::kRead);
  }
}

// Range scan: go to the leaf for lo like a Get. Count keys from lo to hi
// inclusive. If every key in the leaf is at most hi and there is a next leaf,
// R the next leaf and continue. Stop at the first key above hi.
long long BPlusTree::RangeScan(long long lo, long long hi) {
  int leaf = Descend(lo).back();
  Touch(leaf, AccessKind::kRead);
  long long count = 0;
  while (true) {
    bool passed_hi = false;
    for (long long k : nodes_[leaf].keys) {
      if (k > hi) {
        passed_hi = true;
        break;
      }
      if (k >= lo) ++count;
    }
    if (passed_hi || nodes_[leaf].next < 0) break;
    leaf = nodes_[leaf].next;
    Touch(leaf, AccessKind::kRead);
  }
  range_keys_ += count;
  return count;
}

// Leaf split: the left leaf keeps the first 3 keys; a new right leaf takes the
// last 2 and the old next-leaf pointer. The right leaf's first key is copied up
// as the separator. Access: W new leaf.
void BPlusTree::SplitLeaf(const std::vector<int>& path) {
  const int left = path.back();
  const int right = NewNode(true);  // may reallocate nodes_: index from here on
  Node& l = nodes_[left];
  Node& r = nodes_[right];
  r.keys.assign(l.keys.begin() + 3, l.keys.end());
  l.keys.resize(3);
  r.next = l.next;
  l.next = right;
  ++leaf_splits_;
  Touch(right, AccessKind::kWrite);
  InsertIntoParent(path, static_cast<int>(path.size()) - 1, r.keys.front(),
                   right);
}

// Internal step: W the parent and insert the separator after the pointer to
// the left child. If the parent now has 5 keys, the left node keeps the first
// 2 keys, the middle key moves up, and a new right node takes the last 2 keys
// and the matching children: W new node and repeat one level up. If the root
// splits, create a new root with one key: W new root.
void BPlusTree::InsertIntoParent(const std::vector<int>& path, int level,
                                 long long sep, int right) {
  while (true) {
    const int left = path[level];

    if (level == 0) {  // `left` is the root: grow the tree by one level
      const int root = NewNode(false);
      nodes_[root].keys = {sep};
      nodes_[root].children = {left, right};
      root_ = root;
      ++height_;
      Touch(root, AccessKind::kWrite);
      return;
    }

    const int parent = path[level - 1];
    {
      Node& p = nodes_[parent];
      const auto pos = static_cast<std::size_t>(
          std::find(p.children.begin(), p.children.end(), left) -
          p.children.begin());
      p.keys.insert(p.keys.begin() + pos, sep);
      p.children.insert(p.children.begin() + pos + 1, right);
    }
    Touch(parent, AccessKind::kWrite);
    if (static_cast<int>(nodes_[parent].keys.size()) <= kMaxKeys) return;

    // The parent overflowed (5 keys, 6 children): split it.
    const int new_node = NewNode(false);
    Node& p = nodes_[parent];
    Node& n = nodes_[new_node];
    const long long middle = p.keys[2];
    n.keys.assign(p.keys.begin() + 3, p.keys.end());
    n.children.assign(p.children.begin() + 3, p.children.end());
    p.keys.resize(2);
    p.children.resize(3);
    ++internal_splits_;
    Touch(new_node, AccessKind::kWrite);

    sep = middle;
    right = new_node;
    --level;
  }
}

}  // namespace pageforge
