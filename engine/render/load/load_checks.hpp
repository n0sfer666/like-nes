#pragma once

namespace renderload::checks {

void check(bool ok, const char* what);
int failures();

void adapters_are_picked_by_name();
void times_follow_the_ticks();
void prices_follow_the_slope();
void report_never_invents_a_time();
void overdraw_is_summarized();
void device_checks();

} // namespace renderload::checks
