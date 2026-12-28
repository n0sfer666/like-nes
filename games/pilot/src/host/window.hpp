#pragma once

#include <cstdint>

namespace pilot {

class Session;

// Run the interactive desktop host. A zero frame limit runs until the window closes.
int run_window(Session& game, uint64_t frame_limit);

} // namespace pilot
