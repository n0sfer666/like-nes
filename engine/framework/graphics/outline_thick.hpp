#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "outline_probe.hpp"

namespace framework::graphics::outline {

void insert_apart(const std::vector<Wall>& walls, std::size_t own, const std::vector<Corner>& extra,
                  std::vector<Corner>& out);
std::vector<Corner> split_wall(Prober& prober, std::size_t wall, Pt normal, const Profile& side, const Corner& from,
                               const Corner& to, int64_t wanted);
void measure_thickness(Rim& rim, const std::vector<Wall>& walls, int64_t wanted);
bool relieve_corners(Rim& rim, int64_t wanted);

} // namespace framework::graphics::outline
