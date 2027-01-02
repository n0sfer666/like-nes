#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "bundle_lookup.hpp"
#include "hash.hpp"
#include "platform_fs.hpp"
#include "platform_io.hpp"

namespace probe {

struct Bundle {
    platform::MappedFile file;
    asset::BundleView view;

    bool open(const char* name) {
        return file.open(platform::exe_dir() + "/" + name) && view.open(file.data(), file.size(), false);
    }
    template <typename Table>
    bool table(std::string_view name, Table& out) const {
        const uint8_t* data = nullptr;
        std::size_t size = 0;
        return asset::raw_table(view, asset::fnv1a(name.data(), name.size()), data, size) == asset::LookupFault::Ok &&
               out.open(data, size);
    }
};

} // namespace probe
