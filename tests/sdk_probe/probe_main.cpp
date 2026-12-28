#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "probe_session.hpp"

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    uint32_t frames = 0;
    const std::string_view count = argc == 2 || argc == 3 ? argv[1] : "";
    const auto parsed = std::from_chars(count.data(), count.data() + count.size(), frames);
    if (parsed.ec != std::errc{} || parsed.ptr != count.data() + count.size() || frames == 0) {
        std::fprintf(stderr, "usage: sdk_probe <ticks> [<tuning directory>]\n");
        return 2;
    }
    probe::Session session;
    std::string error;
    if (session.open(platform::exe_dir() + "/probe.bundle", argc == 3 ? argv[2] : "", error))
        return session.run(frames);
    std::fprintf(stderr, "sdk_probe: %s\n", error.c_str());
    return 1;
}
