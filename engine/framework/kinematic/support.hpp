#pragma once

#include "collision.hpp"

namespace framework::kinematic {

// Скорость опоры. Невалидные, статические и отдыхающие тела неподвижны.
Vec2 support_velocity(const CollisionScene& scene, physics::BodyId support);

// Перенос на скорость опоры, умноженную на dt. Возвращает false, если вертикальный перенос
// невозможен из-за пересечения; горизонтальный перенос при блокировке оставляет тело на месте.
bool carry_by_support(const CollisionScene& scene, const CollisionShape& shape,
                      physics::BodyId support, fix32 dt, Vec2& position);

// То же правило для заданного смещения. Сначала пробуется всё смещение, затем при блокировке —
// только вертикальная составляющая.
bool carry_by(const CollisionScene& scene, const CollisionShape& shape, Vec2 carry, Vec2& position);

} // namespace framework::kinematic
