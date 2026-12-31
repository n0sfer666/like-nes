fn fs_swap(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    return vec4f(mix(c.rgb, c.bgr, s.p0.x), c.a);
}
