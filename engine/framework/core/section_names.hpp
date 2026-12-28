#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string_view>

#include "section_open.hpp"

namespace framework::core {

using SectionNameRanks = std::map<uint32_t, std::size_t>;

// Rank valid ASCII identifiers once per open section. Equal names share a rank, even
// when supplied at different offsets. Rank zero is reserved for an absent name.
bool section_name_ranks(const SectionView& section, SectionNameRanks& out, std::string_view reserved = {});

} // namespace framework::core
