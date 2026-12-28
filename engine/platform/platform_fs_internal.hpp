#pragma once
#include <cstdio>
#include <string>

namespace platform::detail {

// Open for a bounded read and accept only a regular file.
std::FILE* open_regular_read(const std::string& path);

} // namespace platform::detail
