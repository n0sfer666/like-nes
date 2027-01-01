#pragma once
#include <vector>

#include "ribbon_golden.hpp"

namespace ribbon_golden {

struct BakedLine {
    std::vector<render::Point> path;
    bool closed = false;
};

struct BakedWant {
    const char* name = "";
    double turn = 0;
    float scale = 1;
    float from = 0, to = 1;
    render::RibbonStyle style;
    std::vector<render::RibbonStop> stops;
    std::vector<BakedLine> lines;
};

const char* baked_book();
std::vector<BakedWant> baked_sheet();

} // namespace ribbon_golden
