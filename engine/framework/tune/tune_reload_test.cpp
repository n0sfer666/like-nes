#include <chrono>
#include <cstdio>
#include <thread>

#include "platform_args.hpp"
#include "platform_fs.hpp"
#include "platform_process.hpp"
#include "tune_reload.hpp"

namespace {

using namespace framework::tune;
constexpr std::string_view KEYS[] = {"level"};
constexpr std::string_view ONE = "level | 1 | 0..8 step 1 |\r\n";

bool write(const std::string& path, std::string_view text) {
    const auto* data = reinterpret_cast<const uint8_t*>(text.data());
    return platform::write_atomic(path, {data, text.size()});
}

struct Fixture {
    std::string a, b;
    ~Fixture() {
        for (const auto* path : {&a, &b}) {
            platform::remove_file(*path);
            platform::remove_file(*path + ".tmp");
        }
    }
};

bool has(const std::vector<Settings>& values, int a, int b) {
    return values.size() == 2 && values[0].size() == 1 && values[1].size() == 1 &&
           values[0][0].value == fix32::from_int(a) && values[1][0].value == fix32::from_int(b);
}

ReloadResult next_change(Reload& reload, std::vector<Settings>& values, Error& error) {
    for (int i = 0; i <= 200; ++i) {
        const auto result = reload.poll_at_tick(values, error);
        if (result != ReloadResult::Unchanged) return result;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return ReloadResult::Unchanged;
}

bool run(const std::string& dir) {
    const std::string stem = "tune-test-" + std::to_string(platform::process_id());
    const Source topics[] = {{stem + "-a.tune", {"level"}}, {stem + "-b.tune", {"level"}}};
    const Fixture files{dir + "/" + topics[0].filename, dir + "/" + topics[1].filename};
    const char* two = "level | 2 | 0..8 step 1 |\r\n";
    const char* five = "level | 5 | 0..8 step 1 |\r\n";

    std::vector<Settings> live(2);
    Error error;
    for (auto& values : live)
        if (!parse(ONE, KEYS, values, error)) return false;

    Reload missing;
    if (missing.start(files.a, topics, error) || error.path != files.a || !has(live, 1, 1)) return false;
    Reload reload;
    if (!write(files.a, two) || !write(files.b, "bad\n") || !reload.start(dir, topics, error)) return false;
    if (!has(live, 1, 1) || reload.poll_at_tick(live, error) != ReloadResult::Rejected ||
        error.path != files.b || error.line != 1 || !has(live, 1, 1)) return false;
    if (!write(files.b, ONE) || !has(live, 1, 1) ||
        next_change(reload, live, error) != ReloadResult::Applied || !has(live, 2, 1)) return false;

    if (!write(files.a, five) || !write(files.b, "level | 1.5 | 0..8 step 1 |\n") || !has(live, 2, 1) ||
        next_change(reload, live, error) != ReloadResult::Rejected || error.line != 1 || !has(live, 2, 1))
        return false;
    if (!write(files.b, two) || next_change(reload, live, error) != ReloadResult::Applied || !has(live, 5, 2))
        return false;

    const auto six = fix32::from_int(6);
    std::string raw;
    if (!save_value(files.b, KEYS, "level", six, error) || !platform::read_text(files.b, raw) ||
        raw != "level | 6 | 0..8 step 1 |\r\n" || !has(live, 5, 2) ||
        next_change(reload, live, error) != ReloadResult::Applied || !has(live, 5, 6))
        return false;
    if (save_value(files.b, KEYS, "level", fix32::from_int(9), error) || error.path != files.b ||
        error.line != 1 || !platform::read_text(files.b, raw) || raw != "level | 6 | 0..8 step 1 |\r\n")
        return false;
    if (!platform::read_text(files.b, raw, raw.size()) ||
        platform::read_text(files.b, raw, raw.size() - 1) || !raw.empty())
        return false;

    if (!platform::remove_file(files.a) || next_change(reload, live, error) != ReloadResult::Rejected ||
        error.path != files.a || !has(live, 5, 6)) return false;
    return write(files.a, ONE) && next_change(reload, live, error) == ReloadResult::Applied && has(live, 1, 6);
}

bool refuses_file(const std::string& dir, const std::string& name) {
    const Source sources[] = {{name, {"level"}}};
    std::vector<Settings> live(1);
    Error error;
    Reload reload;
    return parse(ONE, KEYS, live.front(), error) && reload.start(dir, sources, error) &&
           reload.poll_at_tick(live, error) == ReloadResult::Rejected &&
           error.path == dir + "/" + name && live.size() == 1 && live.front().size() == 1 &&
           live.front()[0].value == fix32::from_int(1);
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    if (argc > 3) return 2;
    const bool ok = argc == 3 ? refuses_file(argv[1], argv[2]) : run(argc == 2 ? argv[1] : platform::exe_dir());
    std::printf("tune-reload: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
