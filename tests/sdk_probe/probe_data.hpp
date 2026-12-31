#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "bundle_view.hpp"
#include "clip_read.hpp"
#include "probe_tuning.hpp"
#include "trim_read.hpp"

namespace probe {

class Data {
public:
    Data() = default;
    Data(const Data&) = delete;
    Data& operator=(const Data&) = delete;

    bool open(const std::string& path, std::string& error);
    const framework::graphics::ClipTable& clips() const { return clips_; }
    const framework::graphics::TrimTable& trims() const { return trims_; }
    const Tuning& tuning() const { return tuning_; }

private:
    std::vector<uint8_t> bytes_;
    asset::BundleView bundle_;
    framework::graphics::ClipTable clips_;
    framework::graphics::TrimTable trims_;
    Tuning tuning_;
};

} // namespace probe
