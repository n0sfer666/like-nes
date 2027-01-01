// docs:begin(dash)
fn fs_dash(s: Sprite) -> vec4f {
    let place = fract((s.path.x + s.p0.y) / s.p0.x);
    return sprite_color(s) * step(place, 0.5);
}
// docs:end(dash)
