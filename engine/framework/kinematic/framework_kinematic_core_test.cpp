#include "collision.hpp"
#include "kinematic_body.hpp"
#include "push.hpp"
#include "slide.hpp"
#include "support.hpp"

#include <cstdio>

namespace {

using namespace framework;
using namespace framework::kinematic;
int failures = 0;
fix32 px(int32_t v) { return fix32::from_int(v); }
void check(bool ok, const char* why) {
    if (!ok) { ++failures; std::printf("  FAIL: %s\n", why); }
}

struct Floor {
    physics::World world{2};
    CollisionScene scene{&world};
    CollisionShape shape{physics::box(px(4), px(8))};
    physics::BodyId id;
    Floor() {
        physics::BodyDesc d;
        d.key = 1;
        d.type = physics::BodyType::Static;
        d.shape = physics::box(px(100), px(4));
        d.position = {fix32{}, px(104)};
        id = world.add(d);
    }
};

using Slide = SlideResult (*)(const CollisionScene&, const CollisionShape&, Vec2, fix32, KinematicBody&);

bool floor_course(Slide slide) {
    Floor f;
    SceneHit hit;
    if (!cast_nearest(f.scene, f.shape, {fix32{}, px(80)}, {fix32{}, px(40)}, hit) || hit.body.index != f.id.index) return false;
    KinematicBody body;
    body.position = {fix32{}, px(80)};
    body.velocity = {px(40), px(40)};
    slide(f.scene, f.shape, {px(40), px(40)}, px(1), body);
    GroundInfo ground;
    return px(90) < body.position.y && body.position.y < px(92) && body.position.x == px(40) &&
           body.velocity.y == fix32{} && body.hit_ceiling == false && body.hit_wall == false &&
           body.on_ground && body.support.index == f.id.index && !body.support_oneway &&
           probe_ground(f.scene, f.shape, body.position, px(1), &ground) &&
           ground.body.index == f.id.index && !ground.oneway;
}

bool one_way_support_is_stored() {
    tilemap::TileGrid grid{{fix32{}, fix32{}}, px(16), 8, 8};
    grid.set(1, 3, tilemap::TILE_SOLID | tilemap::TILE_ONEWAY);
    const CollisionScene scene{nullptr, &grid};
    const CollisionShape shape{physics::box(px(4), px(4))};
    KinematicBody body;
    body.position = {px(24), px(44) - SKIN};
    move_and_slide(scene, shape, {}, px(1), body);
    return body.on_ground && !body.support.valid() && body.support_oneway;
}

bool contact_flags_are_stored(bool ceiling) {
    physics::World world(1);
    physics::BodyDesc obstacle;
    obstacle.key = 1;
    obstacle.type = physics::BodyType::Static;
    obstacle.shape = ceiling ? physics::box(px(100), px(4)) : physics::box(px(4), px(100));
    obstacle.position = ceiling ? Vec2{fix32{}, -px(10)} : Vec2{px(10), fix32{}};
    world.add(obstacle);
    const CollisionScene scene{&world};
    const CollisionShape shape{physics::box(px(4), px(4))};
    KinematicBody body;
    const Vec2 travel = ceiling ? Vec2{fix32{}, -px(10)} : Vec2{px(20), fix32{}};
    body.velocity = travel;
    move_and_slide(scene, shape, travel, px(1), body);
    return body.hit_ceiling == ceiling && body.hit_wall != ceiling;
}

SlideResult through_floor(const CollisionScene&, const CollisionShape&, Vec2 travel, fix32,
                          KinematicBody& body) {
    body.position = body.position + travel;
    return {};
}

using FloorRule = bool (*)(Vec2, fix32);

bool slopes(FloorRule floor) {
    return floor({fix32{}, -px(1)}, fix32{}) && !floor({px(1), fix32{}}, px(100)) &&
           floor({px(1), -px(1)}, px(1)) && !floor({px(1), -px(1)}, fix32{}) &&
           floor({px(2), -px(1)}, px(2)) && !floor({px(2) + fix32::from_raw(1), -px(1)}, px(2)) &&
           floor({px(3), -px(1)}, px(3)) && !floor({px(3), -px(1)}, px(2)) &&
           !floor({px(1), -px(1)}, -px(1)) && !floor({fix32{}, px(1)}, px(100));
}

bool gameplay_capped_floor(Vec2 normal, fix32 slope) {
    const fix32 limit = clamp_fix(slope, fix32{}, px(2));
    return normal.y.raw < 0 && !(limit * abs_fix(normal.y) < abs_fix(normal.x));
}

bool carry(bool real) {
    Floor f;
    physics::BodyDesc d;
    d.key = 2;
    d.type = physics::BodyType::Kinematic;
    d.shape = physics::box(px(8), px(4));
    d.position = {px(200), px(200)};
    const physics::BodyId id = f.world.add(d);
    f.world.mutate(id).velocity = {px(60), fix32{}};
    Vec2 at;
    const fix32 dt = px(1) / px(60);
    if (real && !carry_by_support(f.scene, f.shape, id, dt, at)) return false;
    return at.x == px(60) * dt && at.y == fix32{} &&
           support_velocity(f.scene, f.id).x == fix32{} &&
           support_velocity(f.scene, physics::BodyId{999}).x == fix32{};
}

bool pushed(bool real) {
    physics::World world(1);
    physics::BodyDesc d;
    d.key = 1;
    d.type = physics::BodyType::Kinematic;
    d.shape = physics::box(px(10), px(10));
    const physics::BodyId id = world.add(d);
    world.mutate(id).velocity = {px(60), fix32{}};
    const CollisionScene scene{&world};
    const CollisionShape shape{physics::box(px(4), px(8))};
    KinematicBody body;
    body.position = {px(13), fix32{}};
    if (real) moved_by_world(scene, shape, px(1) / px(60), body);
    return px(13) < body.position.x && body.position.y == fix32{} && !body.crushed;
}

bool pinned_push_sets_crushed() {
    physics::World world(2);
    physics::BodyDesc mover;
    mover.key = 1;
    mover.type = physics::BodyType::Kinematic;
    mover.shape = physics::box(px(10), px(10));
    const physics::BodyId mover_id = world.add(mover);
    world.mutate(mover_id).velocity = {px(60), fix32{}};
    physics::BodyDesc wall;
    wall.key = 2;
    wall.type = physics::BodyType::Static;
    wall.shape = physics::box(px(3), px(10));
    wall.position = {px(19), fix32{}};
    world.add(wall);

    const CollisionScene scene{&world};
    const CollisionShape shape{physics::box(px(4), px(8))};
    KinematicBody body;
    body.position = {px(13), fix32{}};
    return !moved_by_world(scene, shape, px(1) / px(60), body) && body.crushed &&
           body.position.x == px(13);
}

bool state_keeps_observations() {
    KinematicBody body;
    body.position = {px(1), px(2)};
    body.velocity = {px(3), px(4)};
    body.on_ground = true;
    body.hit_ceiling = true;
    body.hit_wall = true;
    body.support = physics::BodyId{7};
    body.support_oneway = true;
    body.crushed = true;
    return body.position.x == px(1) && body.position.y == px(2) && body.velocity.x == px(3) &&
           body.velocity.y == px(4) && body.on_ground && body.hit_ceiling && body.hit_wall &&
           body.support.index == 7 && body.support_oneway && body.crushed;
}

} // namespace

int main() {
    check(state_keeps_observations(), "kinematic state stores motion, contacts, support and crush fact");
    check(floor_course(move_and_slide) && !floor_course(through_floor),
          "collision, slide and ground probe stop at the floor; the no-collision control falls through");
    check(one_way_support_is_stored(), "slide stores the support and one-way facts from its ground probe");
    check(contact_flags_are_stored(false) && contact_flags_are_stored(true),
          "slide stores wall and ceiling contacts");
    check(slopes(is_floor) && !slopes(gameplay_capped_floor),
          "slope predicates use the caller threshold without a gameplay cap");
    check(is_ceiling({px(1), px(1)}, px(1)) && !is_ceiling({px(1), -px(1)}, px(1)), "ceiling reverses the floor normal");
    check(carry(true) && !carry(false), "support carries by velocity times dt; static and invalid supports stay still");
    check(pushed(true) && !pushed(false), "a kinematic side pushes an overlapping hull; ignoring it leaves the hull behind");
    check(pinned_push_sets_crushed(), "world movement records when a push is blocked");
    std::printf("framework-kinematic-core: %s\n", failures == 0 ? "PASS" : "FAIL");
    return failures == 0 ? 0 : 1;
}
