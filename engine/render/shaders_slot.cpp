#include "shaders_slot.hpp"

#include "effect_module.hpp"

// Проход слота рисует ТЕ ЖЕ квады, что и проход материалов, но пишет не цвет, а величину из
// текстурного слота материала. Вершинная функция одна на оба буфера, фрагментных две: буфер
// выбирается ТОЧКОЙ ВХОДА из `Desc`, а материалы внутри буфера отличает привязанная карта, то
// есть данные, а не ветка.
//
// Альфа спрайта — покрытие: за кромкой круга ни нормали, ни перекрытия нет, и туда обязано
// остаться значение очистки. Смешивание по альфе делает это одним правилом вместо `discard`,
// который на кромке дал бы ступеньку вместо перехода.
std::string slot_pass_wgsl() {
    // ascii: allow комментарии внутри исходника шейдера
    return mat::detail::effect_prologue(false) + R"WGSL(
fn slot_cover(s: Sprite) -> f32 { return sprite_at(s, vec2f(0.0)).a; }

fn slot_at(s: Sprite) -> vec4f {
    let size = vec2f(textureDimensions(quad_aux));
    let at = (s.texel - s.cell.xy) / s.cell.zw * size;
    return textureLoad(quad_aux, vec2i(clamp(at, vec2f(0.0), size - 1.0)), 0);
}

@fragment
fn fs_normal(in: QuadOut) -> @location(0) vec4f {
    let s = quad_sprite(in);
    let cover = slot_cover(s);
    let n = slot_at(s).xyz;
    return vec4f(n * cover, cover);
}

// Перекрытие живёт в канале R по контракту `slot_textures.hpp`: 0 не перекрывает ничего, 1 —
// целиком. Пишется во все три канала, чтобы буфер читался глазами при отладке тем же просмотрщиком.
@fragment
fn fs_occluder(in: QuadOut) -> @location(0) vec4f {
    let s = quad_sprite(in);
    let cover = slot_cover(s);
    let o = slot_at(s).r;
    return vec4f(vec3f(o * cover), cover);
}
)WGSL";
}
