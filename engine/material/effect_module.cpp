#include "effect_module.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <utility>

#include "effect_wgsl.hpp"
#include "quad_wgsl.hpp"

namespace mat::detail {
namespace {

int lines(const std::string& text) {
    return static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}

std::string without_comments(const char* wgsl) {
    std::string code = wgsl;
    int depth = 0;
    bool line_comment = false;
    for (std::size_t i = 0; i < code.size(); ++i) {
        const char next = i + 1 < code.size() ? code[i + 1] : '\0';
        if (code[i] == '\n') {
            line_comment = false;
            continue;
        }
        if (line_comment) {
            code[i] = ' ';
            continue;
        }
        const bool open = code[i] == '/' && next == '*';
        const bool close = depth > 0 && code[i] == '*' && next == '/';
        if (open || close) {
            depth += open ? 1 : -1;
            code[i] = code[i + 1] = ' ';
            ++i;
            continue;
        }
        line_comment = depth == 0 && code[i] == '/' && next == '/';
        if (line_comment || depth > 0) code[i] = ' ';
    }
    return code;
}

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

bool blank(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

// Имя обязано быть ЦЕЛЫМ словом между `fn` и `(`: `fs_flash` встречается внутри `fs_flash_extra` и
// в вызовах, и подстрока молча превратила бы опечатку в чужой эффект.
std::size_t find_entry(const std::string& code, const std::string& entry) {
    if (entry.empty()) return std::string::npos;
    for (std::size_t at = code.find(entry); at != std::string::npos; at = code.find(entry, at + 1)) {
        std::size_t right = at + entry.size();
        while (right < code.size() && blank(code[right])) ++right;
        std::size_t left = at;
        while (left > 0 && blank(code[left - 1])) --left;
        if (right == code.size() || code[right] != '(' || left == at || left < 2) continue;
        if (code.compare(left - 2, 2, "fn") == 0 && (left == 2 || !word_char(code[left - 3]))) return at;
    }
    return std::string::npos;
}

} // namespace

bool has_entry(const char* wgsl, const char* entry) {
    return wgsl && entry && find_entry(without_comments(wgsl), entry) != std::string::npos;
}

std::string effect_prologue(bool srgb) {
    return std::string(render::QUAD_PLACE_WGSL) + render::QUAD_SOURCE_WGSL + EFFECT_VERTEX_WGSL +
           (srgb ? EFFECT_SRGB_WGSL : EFFECT_UNORM_WGSL) + EFFECT_SPRITE_WGSL + EFFECT_RESULT_WGSL;
}

std::string wrapped_entry(const char* entry) {
    return std::string("quad_entry_") + entry;
}

std::vector<const char*> effect_entries(const Table& table) {
    std::vector<const char*> out;
    for (uint32_t i = 0; i < table.count(); ++i) {
        const char* entry = table.shader(i);
        const bool known = std::any_of(out.begin(), out.end(), [entry](const char* e) {
            return std::strcmp(e, entry) == 0;
        });
        if (!known) out.push_back(entry);
    }
    return out;
}

EffectModule compose_module(std::string prologue, const char* author, std::span<const char* const> entries,
                            std::span<const EntryWrapper> wrappers) {
    EffectModule m;
    std::string text = author;
    if (text.empty() || text.back() != '\n') text += '\n';
    m.wgsl = std::move(prologue);
    m.prologue_lines = lines(m.wgsl);
    m.author_lines = lines(text);
    m.wgsl += text;
    const std::string code = without_comments(author);
    for (const char* entry : entries) {
        const std::size_t at = find_entry(code, entry);
        if (at == std::string::npos) continue;
        for (const EntryWrapper wrapper : wrappers) {
            m.entry_lines.push_back(lines(code.substr(0, at)) + 1);
            m.wgsl += wrapper(entry) + '\n';
        }
    }
    return m;
}

EffectModule compose_effects(const char* author, std::span<const char* const> entries, bool srgb) {
    const EntryWrapper quad[] = {[](const std::string& entry) {
        return "@fragment fn " + wrapped_entry(entry.c_str()) +
               "(in: QuadOut) -> @location(0) vec4<f32> { return quad_result(" + entry + "(quad_sprite(in))); }";
    }};
    return compose_module(effect_prologue(srgb), author, entries, quad);
}

ShaderDiag locate(ShaderDiag diag, const EffectModule& module) {
    if (diag.line <= 0) return diag;
    diag.line -= module.prologue_lines;
    if (diag.line < 1) {
        diag.line = 0;
        diag.col = 0;
    } else if (diag.line > module.author_lines) {
        const auto wrapper = static_cast<std::size_t>(diag.line - module.author_lines - 1);
        diag.line = wrapper < module.entry_lines.size() ? module.entry_lines[wrapper] : module.author_lines;
        diag.col = 1;
    }
    return diag;
}

} // namespace mat::detail
