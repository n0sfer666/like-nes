#include <cstdio>
#include <string>

#include "effect_module.hpp"

namespace {

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("material-effect-module: FAIL: %s\n", what);
    ++fails;
}

int line_of(const std::string& text, const std::string& needle) {
    const std::size_t at = text.find(needle);
    if (at == std::string::npos) return 0;
    int line = 1;
    for (std::size_t i = 0; i < at; ++i) line += text[i] == '\n' ? 1 : 0;
    return line;
}

void entries() {
    using mat::detail::has_entry;
    check(has_entry("fn fs_x(s: Sprite) -> vec4<f32> {", "fs_x"), "a plain declaration");
    check(has_entry("fn\n  fs_x\n(s: Sprite)", "fs_x"), "a declaration split over lines");
    check(has_entry("fn /* old name: */ fs_x /* here */ (s: Sprite)", "fs_x"), "comments inside a declaration");
    check(has_entry("// fn fs_x(\nfn fs_x(s: Sprite)", "fs_x"), "a declaration after its commented copy");
    check(has_entry("fn fs_x(s: Sprite)", "fs_x") && !has_entry("fn fs_x(s: Sprite)", ""), "an empty name");
    check(!has_entry("// fn fs_x(s: Sprite)\n", "fs_x"), "a line comment is not a declaration");
    check(!has_entry("/* fn fs_x(s: Sprite) */", "fs_x"), "a block comment is not a declaration");
    check(!has_entry("/* /* */ fn fs_x(s: Sprite) */", "fs_x"), "a nested block comment is one comment");
    check(!has_entry("fn fs_xy(s: Sprite)", "fs_x"), "a longer name is another function");
    check(!has_entry("fn my_fs_x(s: Sprite)", "fs_x"), "a longer prefix is another function");
    check(!has_entry("let c = fs_x(s);", "fs_x"), "a call is not a declaration");
    check(!has_entry("myfn fs_x(s)", "fs_x"), "a word ending in fn is not the keyword");
}

void lines() {
    const char* author = "// fn fs_b(\nfn fs_a(s: Sprite) -> vec4<f32> { return s.color; }\n\n"
                         "fn fs_b(s: Sprite) -> vec3<f32> { return s.color.rgb; }\n";
    const char* names[] = {"fs_a", "fs_b", "fs_missing"};
    const mat::detail::EffectModule m = mat::detail::compose_effects(author, names, false);
    check(m.wgsl.find(mat::detail::wrapped_entry("fs_missing")) == std::string::npos,
          "a missing effect gets no wrapper");
    mat::ShaderDiag diag;
    diag.col = 7;
    diag.line = line_of(m.wgsl, "fn fs_a(");
    const mat::ShaderDiag own = mat::detail::locate(diag, m);
    check(own.line == 2 && own.col == 7, "an error in the author's text keeps its line and column");
    diag.line = line_of(m.wgsl, mat::detail::wrapped_entry("fs_a"));
    check(mat::detail::locate(diag, m).line == 2, "a wrapper error names the first effect");
    diag.line = line_of(m.wgsl, mat::detail::wrapped_entry("fs_b"));
    check(mat::detail::locate(diag, m).line == 4, "a wrapper error names the second effect");
    diag.line = 1;
    check(mat::detail::locate(diag, m).line == 0, "an error in the prologue has no author line");
}

} // namespace

int main() {
    entries();
    lines();
    if (fails != 0) return 1;
    std::printf("material-effect-module: PASS\n");
    return 0;
}
