#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <numbers>
#include <utility>

#include "field_make.hpp"
#include "mesh_golden.hpp"

namespace mesh_golden {
namespace {

using field_golden::Loop;
using field_golden::Spot;
using render::paint_gradient;
using render::paint_solid;
using render::paint_texture;

constexpr double PI = std::numbers::pi;
constexpr uint32_t CURVE_STEPS = 256;

std::string number(double v) {
    char text[32];
    std::snprintf(text, sizeof(text), " %.6f", v);
    return text;
}

struct Pen {
    std::string path;
    std::vector<Loop> loops;

    void polygon(std::initializer_list<Spot> points) {
        Loop loop(points);
        path += "M";
        for (const Spot p : loop) path += number(p.x) + number(p.y);
        path += " Z ";
        loops.push_back(std::move(loop));
    }
    void move(Spot p) {
        path += "M" + number(p.x) + number(p.y);
        loops.push_back({p});
    }
    void line(Spot p) {
        path += " L" + number(p.x) + number(p.y);
        loops.back().push_back(p);
    }
    void curve(Spot b, Spot c, Spot d) {
        const Spot a = loops.back().back();
        path += " C" + number(b.x) + number(b.y) + number(c.x) + number(c.y) + number(d.x) + number(d.y);
        for (uint32_t i = 1; i <= CURVE_STEPS; ++i) {
            const double t = static_cast<double>(i) / CURVE_STEPS, s = 1 - t;
            const double w[4] = {s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t};
            loops.back().push_back({w[0] * a.x + w[1] * b.x + w[2] * c.x + w[3] * d.x,
                                    w[0] * a.y + w[1] * b.y + w[2] * c.y + w[3] * d.y});
        }
    }
    void close() {
        path += " Z ";
        loops.back().pop_back();
    }
    void oval(double rx, double ry, double way) {
        const double k = 0.5522847498;
        const double x = rx * way;
        move({x, 0});
        curve({x, ry * k}, {x * k, ry}, {0, ry});
        curve({-x * k, ry}, {-x, ry * k}, {-x, 0});
        curve({-x, -ry * k}, {-x * k, -ry}, {0, -ry});
        curve({x * k, -ry}, {x, -ry * k}, {x, 0});
        close();
    }
};

struct Desk {
    Sheet sheet;
    std::vector<std::pair<std::string, field_golden::Part>> parts;

    void shape(const std::string& name, const char* rule, const Pen& pen) {
        sheet.book += "shape|" + name + "|" + rule + "\npath|" + pen.path + "\n";
        parts.push_back({name, {{}, pen.loops, 1}});
    }
    void raise(std::vector<Loop> loops, double fade) {
        parts.back().second.loops = std::move(loops);
        parts.back().second.fade = fade;
    }
    void put(const std::string& name, const render::ShapePaint& fill, double turn = 0, float scale = 1,
             Spot nudge = {0.3, -0.2}, bool soft = true) {
        const auto at = static_cast<uint32_t>(sheet.shapes.size());
        const double x = at % 6 * field_golden::CELL + field_golden::CELL / 2.0 + nudge.x;
        const double y = at / 6 * field_golden::CELL + field_golden::CELL / 2.0 + nudge.y;
        const render::ShapePlace place{{static_cast<float>(x), static_cast<float>(y)},
                                       {static_cast<float>(std::cos(turn)), static_cast<float>(std::sin(turn))},
                                       scale};
        for (const auto& [known, part] : parts)
            if (known == name) sheet.shapes.push_back({{part}, place, {.fill = fill, .soft = soft}, 0, 1});
        sheet.names.push_back(name);
    }
};

void draw_shapes(Desk& d) {
    Pen box, star, ring, leaf, cross, bar, capsule, thread, dumbbell, frame, wedge, blunt, worn, bottle, channel;
    box.polygon({{-16, -10}, {16, -10}, {16, 10}, {-16, 10}});
    d.shape("box", "evenodd", box);
    star.polygon({{0, -19}, {5, -6}, {18, -6}, {8, 3}, {12, 17}, {0, 8}, {-12, 17}, {-8, 3}, {-18, -6}, {-5, -6}});
    d.shape("star", "nonzero", star);
    ring.oval(18, 18, 1);
    ring.oval(9, 9, -1);
    d.shape("ring", "nonzero", ring);
    leaf.move({-19, 6});
    leaf.curve({-10, -20}, {10, -18}, {19, -5});
    leaf.curve({8, 4}, {-4, 20}, {-19, 6});
    leaf.close();
    d.shape("leaf", "evenodd", leaf);
    cross.polygon({{-5, -17}, {5, -17}, {5, 17}, {-5, 17}});
    cross.polygon({{-17, -5}, {17, -5}, {17, 5}, {-17, 5}});
    d.shape("cross", "nonzero", cross);
    d.raise({{{-5, -17}, {5, -17}, {5, -5}, {17, -5}, {17, 5}, {5, 5}, {5, 17}, {-5, 17}, {-5, 5}, {-17, 5},
              {-17, -5}, {-5, -5}}}, 1);
    bar.polygon({{-18, -0.2}, {18, -0.2}, {18, 0.2}, {-18, 0.2}});
    d.shape("bar", "evenodd", bar);
    d.raise(field_golden::round_rect({}, 18.3, 0.5, 0.3, 0).loops, 0.4);
    capsule.move({-17.8, -0.2});
    capsule.line({17.8, -0.2});
    capsule.curve({17.9105, -0.2}, {18, -0.1105}, {18, 0});
    capsule.curve({18, 0.1105}, {17.9105, 0.2}, {17.8, 0.2});
    capsule.line({-17.8, 0.2});
    capsule.curve({-17.9105, 0.2}, {-18, 0.1105}, {-18, 0});
    capsule.curve({-18, -0.1105}, {-17.9105, -0.2}, {-17.8, -0.2});
    capsule.close();
    d.shape("capsule", "nonzero", capsule);
    d.raise(field_golden::round_rect({}, 18.3, 0.5, 0.5, 0).loops, 0.4);
    thread.polygon({{-18, -0.5}, {18, -0.5}, {18, 0.5}, {-18, 0.5}});
    d.shape("thread", "evenodd", thread);
    dumbbell.polygon({{-20, -8}, {-12, -8}, {-12, -0.2}, {12, -0.2}, {12, -8}, {20, -8}, {20, 8}, {12, 8}, {12, 0.2},
                      {-12, 0.2}, {-12, 8}, {-20, 8}});
    d.shape("dumbbell", "nonzero", dumbbell);
    wedge.polygon({{-20, 0}, {20, -5}, {20, 5}});
    d.shape("wedge", "nonzero", wedge);
    blunt.polygon({{-20, -0.1}, {20, -6}, {20, 6}, {-20, 0.1}});
    d.shape("blunt", "nonzero", blunt);
    worn.polygon({{-9.9, -10}, {9.9, -10}, {10, -9.9}, {10, 9.9}, {9.9, 10}, {-9.9, 10}, {-10, 9.9}, {-10, -9.9}});
    d.shape("worn", "nonzero", worn);
    bottle.polygon({{-20, -0.1}, {-4, -0.1}, {12, -6}, {20, -6}, {20, 6}, {12, 6}, {-4, 0.1}, {-20, 0.1}});
    d.shape("bottle", "nonzero", bottle);
    channel.polygon({{-20, -8}, {20, -8}, {20, 6}, {14, 6}, {14, -7.6}, {-14, -7.6}, {-14, 6}, {-20, 6}});
    d.shape("channel", "nonzero", channel);
    frame.polygon({{-17, -13}, {17, -13}, {17, 13}, {-17, 13}});
    frame.polygon({{-12, -8}, {12, -8}, {12, 8}, {-12, 8}});
    d.shape("frame", "evenodd", frame);
}

} // namespace

Sheet sheet() {
    Desk d;
    d.sheet.book = "scale|0.5|8\n";
    draw_shapes(d);
    d.put("box", paint_solid(0xff6030ff));
    d.put("star", paint_solid(0x40ff80ff), 0.35);
    d.put("ring", paint_solid(0xffe040ff));
    d.put("leaf", paint_solid(0x60c0ffa0), -0.8);
    d.put("cross", paint_solid(0xff80c080), 0.5);
    d.put("frame", paint_solid(0xc0ff40ff), 0.2);
    d.put("bar", paint_solid(0xffffffff), 0.4);
    d.put("bar", paint_solid(0xffffffff), -1.2);
    d.put("box", paint_gradient({-16, 0}, 0x000000ff, {16, 0}, 0xffffffff), 0.1);
    d.put("ring", paint_gradient({-12, -12}, 0xff2020ff, {12, 12}, 0x20ff2020), 0.8);
    d.put("box", paint_texture(0, -16, -10, 32, 20, 0, 0, field_golden::TEX, field_golden::TEX), 0, 1, {});
    d.put("box", paint_texture(0, -16, -10, 32, 20, 1, 1, 2, 3, 0xffa0ffc0), PI / 2, 1, {});
    d.put("star", paint_solid(0xf0f0f0ff), -0.4, 0.5f);
    d.put("ring", paint_solid(0x30d0c0ff), 0, 0.5f);
    d.put("leaf", paint_solid(0xffa020ff), 2.1, 1.15f);
    d.put("star", paint_solid(0xa080ffff), 1.3, 1, {0.3, -0.2}, false);
    d.put("cross", paint_gradient({0, -17}, 0xffff00ff, {0, 17}, 0x0000ffff), -0.25, 1.2f);
    d.put("frame", paint_solid(0xff4060ff), -0.6, 0.75f);
    d.put("capsule", paint_solid(0xffffffff), 0.4);
    d.put("capsule", paint_solid(0x80ffffff), 0, 1, {0.3, 0.5});
    d.put("thread", paint_solid(0xffffffff), 0.4);
    d.put("thread", paint_solid(0xffffffff), 0, 1, {0, 0.476});
    return d.sheet;
}

} // namespace mesh_golden
