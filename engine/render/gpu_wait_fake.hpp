#pragma once
#include <cstdint>

namespace gpu_wait_fake {

struct Queue {
    uint32_t busy_polls = 0;
    uint32_t polls = 0;
    uint32_t blocking = 0;
};

Queue& queue();

} // namespace gpu_wait_fake
