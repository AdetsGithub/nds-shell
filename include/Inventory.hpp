#pragma once
#include <cstddef>
#include <ostream>
#include <string>

// Stream a metadata-only, bounded JSON-lines inventory. Never follow symlinks.
// Returns errno-style errors; a truncated inventory returns E2BIG.
int WriteInventory(const std::string &root, std::ostream &out, size_t limit = 8192);
