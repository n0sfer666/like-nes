#include <cstdio>

#include "load_checks.hpp"

int main() {
    using namespace renderload::checks;
    adapters_are_picked_by_name();
    times_follow_the_ticks();
    prices_follow_the_slope();
    report_never_invents_a_time();
    overdraw_is_summarized();
    device_checks();
    std::printf("render-load: %s\n", failures() == 0 ? "PASS" : "FAIL");
    return failures() == 0 ? 0 : 1;
}
