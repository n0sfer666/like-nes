#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "load_adapter.hpp"
#include "load_checks.hpp"
#include "load_report.hpp"
#include "pass_times.hpp"

namespace renderload::checks {
namespace {

int fails = 0;

bool near(double a, double b) { return std::abs(a - b) < 1e-9; }
bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

AdapterInfo adapter(const char* name, WGPUBackendType backend) {
    AdapterInfo info;
    info.name = name;
    info.backend = backend;
    return info;
}

} // namespace

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("  FAIL: %s\n", what);
    ++fails;
}

int failures() { return fails; }

void adapters_are_picked_by_name() {
    const std::vector<AdapterInfo> laptop = {
        adapter("NVIDIA GeForce MX150", WGPUBackendType_Vulkan),
        adapter("Intel(R) UHD Graphics 620", WGPUBackendType_Vulkan)};
    const Pick intel = pick_adapter(laptop, "uhd");
    check(intel.result == PickResult::One && intel.index == 1, "the name picks the second adapter");
    check(pick_adapter(laptop, "").result == PickResult::Many, "two adapters need a name");
    check(pick_adapter(laptop, "Radeon").result == PickResult::None, "an unknown name is refused");
    check(pick_adapter({}, "").result == PickResult::None, "no adapters is a refusal");
    const std::vector<AdapterInfo> twice = {
        adapter("Intel(R) UHD Graphics 620", WGPUBackendType_Vulkan),
        adapter("Intel(R) UHD Graphics 620", WGPUBackendType_D3D12)};
    check(pick_adapter(twice, "UHD").result == PickResult::Many, "one card on two backends is refused");

    WGPUBackendType backend = WGPUBackendType_Undefined;
    check(backend_from_word("dx12", backend) && backend == WGPUBackendType_D3D12, "dx12 is a backend");
    check(!backend_from_word("dx11", backend), "dx11 is not a backend");
    check(has(describe(laptop[1]), "UHD Graphics 620 | vulkan"), "the report names card and backend");
}

void times_follow_the_ticks() {
    const std::array<uint64_t, 4> apart = {1000, 3000, 4000, 9000};
    const auto a = frame_times(apart, 1000.0);
    check(a && near(a->passes_ms[0], 2) && near(a->passes_ms[1], 5) && near(a->frame_ms, 8),
          "passes apart are timed on their own");
    const std::array<uint64_t, 4> overlapping = {1000, 5000, 2000, 9000};
    const auto o = frame_times(overlapping, 1000.0);
    check(o && near(o->passes_ms[0], 4) && near(o->passes_ms[1], 4) && near(o->frame_ms, 8),
          "an overlap is counted once");
    const std::array<uint64_t, 4> unwritten = {1000, 5000, 6000, 0};
    check(!frame_times(unwritten, 1000.0), "a pass without an end stamp drops the frame");
    const std::array<uint64_t, 4> stale = {1000, 5000, 400, 500};
    check(!frame_times(stale, 1000.0), "stamps of an earlier frame drop the frame");
    check(frame_times(apart, 1000.0, 1000) && !frame_times(apart, 1000.0, 1001),
          "a frame read before is not measured again");
    const std::array<uint64_t, 4> stale_first = {1000, 90001000, 90001000, 90002000};
    check(!frame_times(stale_first, 1.0, 90000000), "a stale first stamp drops the frame");
    const std::array<uint64_t, 2> frozen = {1000, 1000};
    check(!frame_times(frozen, 1000.0), "a frozen clock is not a zero-length frame");
    check(!frame_times(apart, 0.0), "no clock ratio, no times");

    const std::array<uint64_t, 8> gaps = {900, 950, 1000, 400, 2000, 2500, 0, 3000};
    std::array<uint64_t, 8> kept{};
    std::array<uint32_t, 4> passes{};
    check(render::keep_written(gaps, 950, kept, passes) == 1 && passes[0] == 2 && kept[0] == 2000 && kept[1] == 2500,
          "a pass without fresh stamps leaves the others");
    check(render::keep_written(unwritten, 0, kept, passes) == 1 && passes[0] == 0, "a missing end drops one pass");

    const auto ratio = render::steady_ratio(80.0, 82.0);
    check(ratio && near(*ratio, 81), "a steady clock gives its ratio");
    check(!render::steady_ratio(80.0, 90.0) && !render::steady_ratio(80.0, 0.0), "an unsteady clock is refused");

    Samples samples;
    for (int i = 200; i > 0; --i) samples.add(i);
    check(near(samples.percentile(50), 100) && near(samples.percentile(99), 198), "percentiles");
}

void prices_follow_the_slope() {
    const auto price = price_per_unit({4, 3.0}, {16, 9.0});
    check(price && near(*price, 0.5), "the fixed cost stays out of the price");
    check(!price_per_unit({4, 3.0}, {16, 3.0}), "equal times give no price");
    check(!price_per_unit({4, 3.0}, {4, 9.0}), "equal loads give no price");
    check(near(fit_error({LoadPoint{0, 0}, LoadPoint{5, 5}, LoadPoint{10, 10}}), 0), "a line fits");
    check(near(fit_error({LoadPoint{0, 0}, LoadPoint{5, 10}, LoadPoint{10, 10}}), 0.5), "a bend shows");
    check(fit_error({LoadPoint{0, 10}, LoadPoint{5, 10.5}, LoadPoint{10, 10.4}}) > 0.5,
          "a bend shows over a large fixed cost");
}

void report_never_invents_a_time() {
    const std::string none = no_gpu_time_text();
    check(has(none, "not supported") && !has(none, "0.0"), "no timestamps is said, not zeroed");
    std::vector<Price> prices;
    for (const double ms : {0.50, 0.20, 0.25}) {
        add_round(prices, "layer", {LoadPoint{0, 1}, LoadPoint{1, 1 + ms}, LoadPoint{2, 1 + 2 * ms}});
        add_round(prices, "flat", {LoadPoint{0, 1}, LoadPoint{1, 1}, LoadPoint{2, ms < 0.3 ? 1.0 : 2.0}});
    }
    check(prices.size() == 2 && prices[0].rounds.size() == 3, "rounds of one price stay together");
    const std::string list = prices_text("price list", prices);
    check(has(list, "not measurable") && !has(list, "0.0000"), "a price without a slope has no number");
    check(has(list, "0.2500  from 0.2000 to 0.5000"), "a price shows its spread");

    const std::array<const char*, 1> names = {"light"};
    Measured slow, fast;
    slow.passes.resize(1);
    fast.passes.resize(1);
    for (int i = 0; i < 100; ++i) {
        const double ms = i < 98 ? 10.0 : 20.0;
        slow.passes[0].add(ms);
        slow.frame.add(ms);
        fast.passes[0].add(10.0);
        fast.frame.add(10.0);
    }
    const std::string text = passes_text("scene with shapes", names, slow);
    check(has(text, "light") && has(text, "10.000") && has(text, "20.000"), "pass rows");
    check(has(text, "at p99, scene with shapes: missed"), "two slow frames in a hundred miss the target");
    check(has(passes_text("scene with shapes", names, fast), ": met"), "a steady frame meets the target");

    EffectTimes effects;
    for (const double ms : {10.0, 20.0, 90.0}) effects.sprites.add(ms);
    for (const double ms : {30.0, 40.0, 70.0}) effects.shapes.add(ms);
    for (const double ms : {1.0, 2.0, 3.0}) effects.shapes_again.add(ms);
    for (const double ms : {21.0, 22.0, 23.0}) effects.next.add(ms);
    const std::string loading = effects_text(effects);
    check(has(loading, "20.000    90.000") && has(loading, "40.000    70.000") &&
              has(loading, " 2.000     3.000") && has(loading, "22.000    23.000"),
          "loading shows the median and the slowest effect");
}

void overdraw_is_summarized() {
    const Overdraw o = summarize_overdraw({0, 2, 4, 2});
    check(near(o.mean, 2) && o.peak == 4 && !o.saturated, "mean and peak");
    const Overdraw full = summarize_overdraw({255, 0});
    check(full.saturated && has(overdraw_text(full), "saturated"), "a full counter is said to be full");
    const std::array<uint8_t, 3> counts = {0, 8, 255};
    const std::vector<uint8_t> px = overdraw_colors(counts);
    check(px.size() == 12 && px[0] == 0 && px[2] == 0 && px[5] == 170 && px[8] == 255 && px[3] == 255,
          "map colors");
}

} // namespace renderload::checks
