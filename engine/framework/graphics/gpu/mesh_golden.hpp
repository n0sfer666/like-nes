#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "field_golden.hpp"
#include "gpu.hpp"
#include "shape_read.hpp"

namespace mesh_golden {

struct Sheet {
    std::string book;
    std::vector<std::string> names;
    std::vector<field_golden::Shape> shapes;
};

struct Baked {
    std::vector<uint64_t> bytes;
    framework::graphics::ShapeTable table;
};

Sheet sheet();
bool bake(const std::string& book, Baked& out);
bool expect(bool ok, const char* what);

int check_order(GpuContext& gpu, const Baked& baked);
int check_neck(GpuContext& gpu, const Baked& baked);
int check_ink(GpuContext& gpu, const Baked& baked);
int check_again(GpuContext& gpu, const Baked& baked);
int check_missing(GpuContext& gpu, const Baked& baked);
int check_load(GpuContext& gpu, const Baked& baked);

} // namespace mesh_golden
