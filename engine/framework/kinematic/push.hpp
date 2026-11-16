#pragma once

#include "collision.hpp"
#include "kinematic_body.hpp"

namespace framework::kinematic {

// Сначала переносит стоящее тело движением его опоры, затем учитывает въезжающие в него тела.
// `standing` и `support` описывают состояние до начала шага; одна и та же опора не применяется
// второй раз как толкатель. false сообщает, что перенос или снос встретил препятствие.
bool moved_by_world(const CollisionScene& scene, const CollisionShape& shape, fix32 dt,
                    KinematicBody& body);

} // namespace framework::kinematic
