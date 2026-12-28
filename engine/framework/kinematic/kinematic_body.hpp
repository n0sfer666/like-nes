#pragma once

#include "fixmath.hpp"
#include "physics_world.hpp"

namespace framework::kinematic {

// Состояние управляемого кинематического тела. Правила движения, ввод и таймеры принадлежат
// вызывающей стороне; здесь остаются координаты, скорость и наблюдаемые результаты контакта.
struct KinematicBody {
    Vec2 position;
    Vec2 velocity;

    bool on_ground = false;
    bool hit_ceiling = false;
    bool hit_wall = false;
    physics::BodyId support{physics::BodyId::INVALID};
    bool support_oneway = false;
    // Факт вжатия в препятствие при переносе или сносе; способ реакции выбирает вызывающая сторона.
    bool crushed = false;
};

} // namespace framework::kinematic
