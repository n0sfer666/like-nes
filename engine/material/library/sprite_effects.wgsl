// Effect library of the engine (spec #18, decision 4: the library is first-class, not examples).
//
// An effect is ONE function `fn fs_name(s: Sprite) -> vec4f`. The engine puts its own text in front
// of this file (vertex stage, bindings, the helpers below) and generates the fragment entry point
// after it, so nothing here declares a binding or an attribute.
//
//   s.p0, s.p1          the eight material parameters, straight values as authored
//   sprite_color(s)     the sprite texel multiplied by the quad tint
//   sprite_at(s, off)   the texel `off` TEXELS away, no tint; transparent outside the sprite's cell
//   aux_at(s)           the texture of slot 1, texel for texel from the corner of the cell, repeated;
//                       linear and premultiplied like the sprite, a `data` texture as stored
//   to_linear(rgb)      authored sRGB colour to linear light
//
// Sprite colour is LINEAR and premultiplied by alpha on every target, and so is the returned value:
// encoding for the target is the engine's last step. Colours in parameters are authored in sRGB, so
// they go through `to_linear` and get multiplied by alpha here.
//
// Parameter slots are NOT free-form: the baker assigns them in declaration order in `library.mat`,
// and the numbers below mirror that assignment. The mirror is pinned by `material_library_test` --
// reordering the rows of `library.mat` without touching this file fails that gate instead of
// silently feeding the shader a value from the wrong offset.

// flash: p0 = tint colour, p1.x = strength (fraction).
fn fs_flash(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    return vec4f(mix(c.rgb, to_linear(s.p0.rgb) * c.a, s.p1.x * s.p0.a), c.a);
}

// outline: p0 = outline colour, p1.x = thickness in texels of the art, rounded to a whole one.
// The ring replaces texels the sprite covers by half or less, so the silhouette is not eaten by
// the outline as thickness grows. Coverage is read without the tint: a sprite fading out
// keeps its silhouette, and the ring fades with it.
fn fs_outline(s: Sprite) -> vec4f {
    if (sprite_at(s, vec2f(0.0)).a > 0.5) {
        return sprite_color(s);
    }
    let r = floor(s.p1.x + 0.5);
    var near = 0.0;
    near = max(near, sprite_at(s, vec2f(r, 0.0)).a);
    near = max(near, sprite_at(s, vec2f(-r, 0.0)).a);
    near = max(near, sprite_at(s, vec2f(0.0, r)).a);
    near = max(near, sprite_at(s, vec2f(0.0, -r)).a);
    near = max(near, sprite_at(s, vec2f(r, r)).a);
    near = max(near, sprite_at(s, vec2f(-r, -r)).a);
    near = max(near, sprite_at(s, vec2f(r, -r)).a);
    near = max(near, sprite_at(s, vec2f(-r, r)).a);
    if (near <= 0.5) {
        return vec4f(0.0);
    }
    return vec4f(to_linear(s.p0.rgb), 1.0) * s.p0.a * s.tint.a;
}

// dissolve: p0 = edge colour, p1.x = threshold (fraction), p1.y = edge width (fraction).
// The colour comes first because the baker packs a vec4 into the lowest free run of four: declared
// after the two scalars it would straddle p0.zw and p1.xy, and a vec4 split across two attributes
// is a trap for the next effect written by hand.
// The noise comes from the aux slot, so the same shader dissolves differently per material
// instance without a second pipeline.
fn fs_dissolve(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    let n = aux_at(s).r;
    if (n < s.p1.x) {
        return vec4f(0.0);
    }
    if (n < s.p1.x + s.p1.y) {
        return vec4f(to_linear(s.p0.rgb), 1.0) * c.a * s.p0.a;
    }
    return c;
}
