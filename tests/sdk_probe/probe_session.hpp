#pragma once
#include <string>
#include <vector>

#include "input_engine.hpp"
#include "lobby.hpp"
#include "probe_data.hpp"
#include "probe_world.hpp"
#include "tune_reload.hpp"

namespace probe {

class Session {
public:
    bool open(const std::string& bundle, const std::string& tuning_dir, std::string& error);
    int run(uint64_t frames);

private:
    void retune();
    void press_keys();

    Data data_;
    Tuning tuning_;
    World world_;
    input::ActionMap map_;
    input::InputEngine engine_{map_};
    framework::input::Lobby lobby_{map_, 1};
    framework::tune::Reload reload_;
    std::vector<framework::tune::Settings> candidate_;
    bool live_ = false, watching_ = false;
};

} // namespace probe
