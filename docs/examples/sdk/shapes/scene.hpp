#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "field_list.hpp"
#include "mesh_list.hpp"
#include "screen.hpp"

inline constexpr uint32_t CELL = 64;
inline constexpr uint32_t WIDTH = CELL * 6;
inline constexpr uint32_t HEIGHT = CELL;

inline constexpr uint32_t SKY = 0x3080e0ff, ROSE = 0xe04060ff, LEAF = 0x40a040ff, GOLD = 0xffcc00ff;
inline constexpr uint32_t WHITE = 0xffffffff;

// docs:begin(capacity)
inline constexpr uint32_t MAX_ITEMS = 16;
inline constexpr uint32_t MAX_SHAPES = 8;
inline constexpr uint32_t MAX_FIELDS = 16;
inline constexpr uint32_t MAX_MESHES = 4;

struct Lists {
    render::DrawItem items[MAX_ITEMS];
    uint64_t keys[MAX_ITEMS];
    render::DrawRun runs[MAX_ITEMS];
    render::FieldCell cells[MAX_FIELDS];
    render::ShapeInstance shapes[MAX_SHAPES];
    render::MeshInstance instances[MAX_MESHES];

    render::DrawList draws{items, keys};
    render::FieldList fields{cells, shapes};
    render::MeshList meshes{instances};
};
// docs:end(capacity)

enum Layer : int16_t { BACK, FRONT, WAVE, ABOVE };

bool fill(Lists& lists, const Screen& screen, uint32_t wave);
std::span<const render::DrawRun> close(Lists& lists, Screen& screen);
