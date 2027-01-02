#include "load_report.hpp"

#include <algorithm>
#include <cstdio>

namespace renderload {
namespace {

std::string row(const char* name, const Samples& samples, uint32_t high = 99) {
    char line[128];
    std::snprintf(line, sizeof(line), "[load]   %-22s %9.3f %9.3f\n", name, samples.percentile(50),
                  samples.percentile(high));
    return line;
}

} // namespace

std::string no_gpu_time_text() {
    return "[load] GPU time: not supported by this adapter and driver, so there are no pass times "
           "and no price list\n";
}

std::string passes_text(const char* scene, std::span<const char* const> names, const Measured& measured) {
    char line[128];
    std::snprintf(line, sizeof(line), "[load] %s\n", scene);
    std::string text = line;
    std::snprintf(line, sizeof(line), "[load]   %-22s %9s %9s\n", "GPU time, ms", "p50", "p99");
    text += line;
    for (size_t i = 0; i < std::min(names.size(), measured.passes.size()); ++i)
        text += row(names[i], measured.passes[i]);
    text += row("whole frame", measured.frame);
    std::snprintf(line, sizeof(line), "[load] frames measured %zu, dropped %u\n",
                  measured.frame.size(), measured.dropped);
    text += line;
    std::snprintf(line, sizeof(line), "[load] target %.1f ms at p99, %s: %s\n", TARGET_MS, scene,
                  measured.frame.percentile(99) <= TARGET_MS ? "met" : "missed");
    return text + line;
}

std::string prices_text(const char* name, std::span<const Price> prices) {
    std::string text = "[load] " + std::string(name) + ", ms of GPU time: median and range of the rounds\n";
    for (const Price& p : prices) {
        char line[160];
        if (p.flat_rounds == 0 && p.rounds.size() > 0)
            std::snprintf(line, sizeof(line), "[load]   %-36s %9.4f  from %.4f to %.4f, line fit off by %.0f%%\n",
                          p.label.c_str(), p.rounds.percentile(50), p.rounds.percentile(0),
                          p.rounds.percentile(100), p.fit_error * 100);
        else
            std::snprintf(line, sizeof(line), "[load]   %-36s not measurable: more work took no longer\n",
                          p.label.c_str());
        text += line;
    }
    return text;
}

std::string effects_text(const EffectTimes& times) {
    return "[load] loading effects of a game, ms of CPU time: median and the slowest\n" +
           row("first, sprites only", times.sprites, 100) + row("first, with shapes", times.shapes, 100) +
           row("each next, with shapes", times.next, 100) + row("first again", times.shapes_again, 100);
}

std::string overdraw_text(const Overdraw& overdraw) {
    char line[160];
    std::snprintf(line, sizeof(line),
                  "[load] overdraw: mean %.2f, peak %u%s (quads only, full-screen passes excluded)\n",
                  overdraw.mean, overdraw.peak, overdraw.saturated ? " or more, saturated" : "");
    return line;
}

} // namespace renderload
