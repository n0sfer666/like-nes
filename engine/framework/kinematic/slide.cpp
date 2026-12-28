#include "slide.hpp"

namespace framework::kinematic {
namespace {

bool is_zero(Vec2 v) { return v.x.raw == 0 && v.y.raw == 0; }

// Снять составляющую вдоль нормали. Нормаль свипа смотрит НАРУЖУ из препятствия (`cast.hpp`),
// поэтому у вектора, направленного в поверхность, проекция отрицательна, и вычитание её
// возвращает вектор в касательную плоскость — то есть даёт скольжение, а не отскок.
Vec2 slide_along(Vec2 v, Vec2 normal) { return v - normal * dot(v, normal); }

} // namespace

SlideResult move_and_slide(const CollisionScene& s, const CollisionShape& shape, Vec2 travel,
                           fix32 max_slope, KinematicBody& body) {
    SlideResult r;
    for (uint32_t pass = 0; pass < SLIDE_PASSES; ++pass) {
        if (is_zero(travel)) break;
        SceneHit hit;
        if (!cast_nearest(s, shape, body.position, travel, hit)) {
            body.position = body.position + travel;
            break;
        }
        // Отход на зазор делается ВДОЛЬ НОРМАЛИ, а не назад по пути: назад по пути он зависел бы от
        // угла подхода — при почти касательном движении отход в зазор по пути уводит на десятки
        // юнитов вбок, а нужен он строго поперёк поверхности.
        //
        // Отход БЕЗУСЛОВНЫЙ, и это стоит проговорить, потому что выглядит он как движение, которого
        // никто не разрешал. Инвариант, который он держит, ровно один: после разбора касания
        // тело отстоит от того, во что упёрлось, на `SKIN`, а не на допуск свипа. Иначе следующий
        // свип — В ЛЮБУЮ СТОРОНУ, включая от поверхности, — вернёт долю пути ноль, и тело
        // залипнет; так терялась скорость движения (`slide.hpp`).
        //
        // Проверить отход собственным свипом НЕЛЬЗЯ, и это не лень: свип отвечает нулём по той же
        // причине — стартуя в допуске у только что задетой поверхности, `cast_shape` отдаёт долю
        // ноль независимо от направления, то есть «проверка» гасила бы ровно тот отход, ради
        // которого заведена. Цена инварианта названа числом: за тик набегает не больше
        // `SLIDE_PASSES * SKIN` = 0.5 юнита, и набегает только на РАЗНЫХ касаниях, каждому из
        // которых зазор нужен самому. Что тело после такого отхода не оказывается вжатым во
        // встречную поверхность, проверяет тест внутренних углов.
        const Vec2 advance = travel * hit.fraction;
        body.position = body.position + advance + hit.normal * SKIN;
        travel = slide_along(travel - advance, hit.normal);
        body.velocity = slide_along(body.velocity, hit.normal);

        // Стена — то, что не пол и не потолок. Три ветки берутся ОДНИМ порогом (`slide.hpp`),
        // потому что склон, проходимый пробой опоры, но объявленный стеной здесь, гасил бы
        // касательное движение.
        if (is_ceiling(hit.normal, max_slope)) r.hit_ceiling = true;
        else if (!is_floor(hit.normal, max_slope)) r.hit_wall = true;
    }
    body.hit_ceiling = r.hit_ceiling;
    body.hit_wall = r.hit_wall;
    GroundInfo ground;
    body.on_ground = probe_ground(s, shape, body.position, max_slope, &ground);
    body.support = body.on_ground ? ground.body : physics::BodyId{physics::BodyId::INVALID};
    body.support_oneway = body.on_ground && ground.oneway;
    return r;
}

bool probe_ground(const CollisionScene& s, const CollisionShape& shape, Vec2 position,
                  fix32 max_slope, GroundInfo* info) {
    SceneHit hit;
    if (!cast_nearest(s, shape, position, {fix32{}, GROUND_PROBE}, hit)) return false;
    // Опора — только поверхность, на которой можно стоять. Свип вниз упирается и в стену, вдоль
    // которой тело скользит: считать её опорой означало бы ошибочно объявить контакт опорой.
    if (!is_floor(hit.normal, max_slope)) return false;
    // Характер опоры отдаётся ТОЛЬКО вместе с самой опорой: не пол — не ответ, и записывать сюда
    // ложь значило бы сказать «опора сплошная» там, где опоры нет вовсе.
    if (info != nullptr) *info = {hit.oneway, hit.body};
    return true;
}

} // namespace framework::kinematic
