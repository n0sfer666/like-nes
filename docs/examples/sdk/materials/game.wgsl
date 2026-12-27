// docs:begin(scanlines)
fn fs_scanlines(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    let light = mix(1.0, aux_at(s).r, s.p0.x);
    return vec4f(c.rgb * light, c.a);
}
// docs:end(scanlines)

fn fs_melt(s: Sprite) -> vec4f {
    if (aux_at(s).r < s.p0.x) {
        return vec4f(0.0);
    }
    return sprite_color(s);
}
