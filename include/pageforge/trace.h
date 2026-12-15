#ifndef PAGEFORGE_TRACE_H
#define PAGEFORGE_TRACE_H

#include <istream>
#include <string>
#include <vector>

#include "pageforge/types.h"

namespace pageforge {

// One line of a trace file: a page id and whether it is a read or a write.
struct TraceEntry {
  PageId page;
  AccessKind kind;
};

// Parses a trace stream (brief, Section 2).
//
// Each meaningful line is "<page_id> <R|W>". Blank lines and lines whose first
// non-space character is '#' are comments and are skipped. R is a read; W is a
// write (which later marks the page dirty).
//
// Throws std::runtime_error with the 1-based line number on a malformed line.
std::vector<TraceEntry> ReadTrace(std::istream& in);

// Opens `path` and parses it with ReadTrace. Throws std::runtime_error if the
// file cannot be opened.
std::vector<TraceEntry> ReadTraceFile(const std::string& path);

}  // namespace pageforge

#endif  // PAGEFORGE_TRACE_H
