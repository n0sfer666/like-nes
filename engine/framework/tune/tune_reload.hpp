#pragma once
#include <span>
#include <string>
#include <vector>

#include "platform_watch.hpp"
#include "tune.hpp"

namespace framework::tune {

struct Source {
    std::string filename;
    std::vector<std::string> keys;
};

enum class ReloadResult { Unchanged, Applied, Rejected };

class Reload {
public:
    // Source files are direct children of directory. The initial load happens at the first tick.
    bool start(const std::string& directory, std::span<const Source> sources, Error& error);
    // Reparse all sources on a change. Publication replaces out in source order only on success.
    ReloadResult poll_at_tick(std::vector<Settings>& out, Error& error);

private:
    platform::Watcher watcher_;
    std::string directory_;
    std::vector<Source> sources_;
    bool first_ = true;
};

} // namespace framework::tune
