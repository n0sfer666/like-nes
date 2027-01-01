fn fs_swap(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    return vec4f(mix(c.rgb, c.bgr, s.p0.x), c.a);
}

fn fs_way(s: Sprite) -> vec4f {
    let far = step(s.p0.x, s.path.x);
    return vec4f(far, step(0.0, s.path.y), 1.0 - far, 1.0);
}
