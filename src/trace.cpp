#include "pageforge/trace.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pageforge {

namespace {

// Returns true and leaves `out` empty for a blank or comment line; otherwise
// fills `out` with the first non-space content. Comments start with '#' at the
// first non-space character.
bool IsSkippable(const std::string& line) {
  for (char c : line) {
    if (c == ' ' || c == '\t' || c == '\r') continue;
    return c == '#';  // first real character decides: '#' -> comment
  }
  return true;  // all whitespace
}

}  // namespace

std::vector<TraceEntry> ReadTrace(std::istream& in) {
  std::vector<TraceEntry> entries;
  std::string line;
  long long line_no = 0;

  while (std::getline(in, line)) {
    ++line_no;
    if (IsSkippable(line)) continue;

    std::istringstream ss(line);
    PageId page = 0;
    std::string kind_token;
    if (!(ss >> page >> kind_token)) {
      throw std::runtime_error("malformed trace line " +
                               std::to_string(line_no) + ": \"" + line + "\"");
    }

    AccessKind kind;
    if (kind_token == "R" || kind_token == "r") {
      kind = AccessKind::kRead;
    } else if (kind_token == "W" || kind_token == "w") {
      kind = AccessKind::kWrite;
    } else {
      throw std::runtime_error("bad access kind on line " +
                               std::to_string(line_no) + ": \"" + kind_token +
                               "\" (expected R or W)");
    }

    entries.push_back(TraceEntry{page, kind});
  }

  return entries;
}

std::vector<TraceEntry> ReadTraceFile(const std::string& path) {
  std::ifstream file(path);
  if (!file) {
    throw std::runtime_error("cannot open trace file: " + path);
  }
  return ReadTrace(file);
}

}  // namespace pageforge
