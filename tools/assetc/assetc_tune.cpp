#include "assetc_tune.hpp"

#include <utility>

namespace asset::manifest {

bool bake_tune(std::string_view text, framework::tune::Schema schema,
               std::vector<uint8_t>& table, KindError& error) {
    framework::tune::Error issue;
    const bool ok = framework::tune::bake(text, schema, table, issue);
    error = {issue.line, std::move(issue.message)};
    return ok;
}

} // namespace asset::manifest
