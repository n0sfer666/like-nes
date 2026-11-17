#include <charconv>
#include <cstdio>
#include <limits>
#include <string_view>

#include "headless.hpp"
#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "window.hpp"

namespace {

struct Options {
    bool headless = false, bot = false;
    uint64_t frames = 0;
    std::string tuning;
    pilot::Scenario scenario = pilot::Scenario::Road;
};

bool parse(int argc, char** argv, Options& out) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (flag == "--headless") out.headless = true;
        else if (flag == "--bot") out.bot = true;
        else if (flag == "--frames") {
            if (i + 1 == argc) return false;
            const std::string_view n = argv[++i];
            const auto result = std::from_chars(n.data(), n.data() + n.size(), out.frames);
            if (result.ec != std::errc{} || result.ptr != n.data() + n.size() || out.frames == 0 ||
                out.frames > std::numeric_limits<uint32_t>::max()) return false;
        } else if (flag == "--tuning-dir") {
            if (i + 1 == argc || std::string_view(argv[i + 1]).starts_with("--")) return false;
            out.tuning = argv[++i];
            if (out.tuning.empty()) return false;
        } else if (flag == "--scenario") {
            if (i + 1 == argc || std::string_view(argv[++i]) != "grab") return false;
            out.scenario = pilot::Scenario::Grab;
        } else return false;
    }
    return out.headless ? out.bot && out.frames > 0 : !out.bot;
}

void usage(std::FILE* output) {
    std::fprintf(output, "usage: game_pilot [--headless --bot --frames N] [--tuning-dir DIR] [--scenario grab]\n");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8(argc, argv);
    Options options;
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        usage(stdout);
        return 0;
    }
    if (!parse(argc, argv, options)) {
        usage(stderr);
        return 2;
    }
    pilot::Session session;
    std::string error;
    if (!session.open(platform::exe_dir() + "/pilot.bundle", options.tuning, options.scenario, error)) {
        std::fprintf(stderr, "pilot: %s\n", error.c_str());
        return 1;
    }
    return options.headless ? pilot::run_headless(session, options.frames) : pilot::run_window(session, options.frames);
}
