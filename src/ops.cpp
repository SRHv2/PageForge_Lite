#include "pageforge/ops.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pageforge {

std::vector<Op> ReadOpsFile(const std::string& path) {
  std::ifstream file(path);
  if (!file) throw std::runtime_error("cannot open ops file: " + path);

  std::vector<Op> ops;
  std::string line;
  long long line_no = 0;
  while (std::getline(file, line)) {
    ++line_no;
    std::istringstream ss(line);
    std::string type;
    if (!(ss >> type) || type[0] == '#') continue;  // blank or comment

    Op op{type[0], 0, 0};
    bool ok = static_cast<bool>(ss >> op.key);
    if (op.type == 'S') ok = ok && static_cast<bool>(ss >> op.hi);
    const bool known = type == "I" || type == "G" || type == "D" || type == "S";
    if (!ok || !known) {
      throw std::runtime_error("malformed ops line " + std::to_string(line_no) +
                               ": \"" + line + "\"");
    }
    ops.push_back(op);
  }
  return ops;
}

}  // namespace pageforge
