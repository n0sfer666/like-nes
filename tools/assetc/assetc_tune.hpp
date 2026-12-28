#pragma once
#include "assetc_kind.hpp"
#include "tune.hpp"

namespace asset::manifest {

// Use in a Kind callback with the schema selected by the logical asset name.
bool bake_tune(std::string_view text, framework::tune::Schema schema,
               std::vector<uint8_t>& table, KindError& error);

} // namespace asset::manifest
