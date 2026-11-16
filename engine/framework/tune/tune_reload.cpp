#include "tune_reload.hpp"

#include <set>
#include <utility>

#include "platform_path.hpp"
#include "tune_detail.hpp"

namespace framework::tune {
namespace {

std::vector<std::string_view> schema_of(const Source& source) {
    return {source.keys.begin(), source.keys.end()};
}

} // namespace

bool Reload::start(const std::string& directory, std::span<const Source> sources, Error& error) {
    error = {directory, 0, {}};
    if (watcher_.valid()) return detail::fail(error, 0, "tune watcher already started");
    if (directory.empty() || directory.find('\0') != directory.npos)
        return detail::fail(error, 0, "invalid tune directory");
    if (sources.empty()) return detail::fail(error, 0, "no tune topics configured");

    const std::string prefix = platform::is_sep(directory.back()) ? directory : directory + "/";
    std::set<std::string_view> filenames;
    for (const auto& source : sources) {
        const auto& name = source.filename;
        error.path = prefix + name;
        if (name.size() <= 5 || !name.ends_with(".tune") || name.find_first_of("/\\:") != name.npos ||
            name.find('\0') != name.npos || !filenames.insert(name).second)
            return detail::fail(error, 0, "invalid or duplicate tune filename");
        std::vector<std::string_view> sorted;
        if (!detail::sort_schema(schema_of(source), sorted, error)) return false;
    }
    if (!watcher_.watch_dir(directory, false)) {
        error = {directory, 0, "cannot watch tune directory: " + watcher_.error()};
        return false;
    }
    directory_ = prefix;
    sources_.assign(sources.begin(), sources.end());
    error = {};
    return true;
}

ReloadResult Reload::poll_at_tick(std::vector<Settings>& out, Error& error) {
    error = {};
    std::vector<std::string> changed;
    if (!watcher_.poll(changed, 0)) {
        error = {directory_, 0, "cannot poll tune directory: " + watcher_.error()};
        return ReloadResult::Rejected;
    }
    if (changed.empty() && !first_) return ReloadResult::Unchanged;
    first_ = false;

    std::vector<Settings> loaded(sources_.size());
    for (std::size_t i = 0; i < sources_.size(); ++i) {
        const Source& source = sources_[i];
        if (!load(directory_ + source.filename, schema_of(source), loaded[i], error))
            return ReloadResult::Rejected;
    }
    out = std::move(loaded);
    return ReloadResult::Applied;
}

} // namespace framework::tune
