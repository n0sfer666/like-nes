#include "gpu_wait.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>

#include "gpu_wait_fake.hpp"

namespace {

using std::chrono::milliseconds;
using Clock = std::chrono::steady_clock;

int fails = 0;

void expect(bool ok, const char* what) {
    if (ok) return;
    ++fails;
    std::printf("gpu-wait: %s\n", what);
}

void drains() {
    gpu_wait_fake::queue() = {.busy_polls = 40};
    expect(render::wait_idle(nullptr), "a queue that drains is idle");
    expect(gpu_wait_fake::queue().polls == 41, "the wait ends with the poll that saw the queue empty");
    expect(gpu_wait_fake::queue().blocking == 0, "the wait never uses the poll that gives up after five seconds");
}

void idle_at_once() {
    gpu_wait_fake::queue() = {};
    expect(render::wait_idle(nullptr, milliseconds(0)), "an empty queue is idle without a wait");
    expect(gpu_wait_fake::queue().polls == 1, "an empty queue takes one poll");
}

void gives_up() {
    constexpr milliseconds LIMIT{60};
    gpu_wait_fake::queue() = {.busy_polls = std::numeric_limits<uint32_t>::max()};
    const Clock::time_point start = Clock::now();
    expect(!render::wait_idle(nullptr, LIMIT), "a stuck queue is not idle");
    expect(Clock::now() - start >= LIMIT, "a stuck queue gets the whole limit");
    expect(gpu_wait_fake::queue().blocking == 0, "a stuck queue is never asked to block");
}

} // namespace

int main() {
    drains();
    idle_at_once();
    gives_up();
    static_assert(render::GPU_WAIT_LIMIT == milliseconds(30000));
    if (fails) {
        std::printf("gpu-wait: FAIL (%d)\n", fails);
        return 1;
    }
    std::printf("gpu-wait: PASS - 3 queues\n");
    return 0;
}
