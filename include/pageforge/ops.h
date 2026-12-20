#ifndef PAGEFORGE_OPS_H
#define PAGEFORGE_OPS_H

#include <string>
#include <vector>

namespace pageforge {

// One line of an operations file (brief, Section 2, "Index simulator"):
//   I <key>       insert
//   G <key>       get
//   D <key>       delete
//   S <lo> <hi>   range scan (B+tree only)
// `key` holds the key (or lo for S); `hi` is used only by S.
struct Op {
  char type;
  long long key;
  long long hi = 0;
};

// Reads an operations file. Blank lines and lines starting with '#' are
// skipped. Throws std::runtime_error on a file that cannot be opened or on a
// malformed line.
std::vector<Op> ReadOpsFile(const std::string& path);

}  // namespace pageforge

#endif  // PAGEFORGE_OPS_H
