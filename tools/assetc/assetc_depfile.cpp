#include "assetc_depfile.hpp"

#include <cstdint>
#include <cstdio>

#include "codec.hpp"
#include "platform_path.hpp"

namespace asset::depfile {
namespace {

void append(std::string& out, const std::string& path, bool backslash_is_sep) {
    for (char c : path) {
        if (c == '\\' && backslash_is_sep) out += '/';
        else if (c == ' ' || c == '#') (out += '\\') += c;
        else if (c == '$') out += "$$";
        else out += c;
    }
}

} // namespace

std::string text(const std::string& target, const std::vector<std::string>& deps,
                 bool backslash_is_sep) {
    std::string out;
    append(out, target, backslash_is_sep);
    out += ':';
    for (const std::string& d : deps) {
        out += ' ';
        append(out, d, backslash_is_sep);
    }
    out += '\n';
    return out;
}

bool write(const std::string& path, const std::string& target,
           const std::vector<std::string>& deps) {
    const std::string body = text(target, deps, platform::is_sep('\\'));
    if (codec::write_file(path, std::vector<uint8_t>(body.begin(), body.end()))) return true;
    std::fprintf(stderr, "[assetc] write failed: %s\n", path.c_str());
    return false;
}

} // namespace asset::depfile
