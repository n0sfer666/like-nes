#pragma once

#include <span>
#include <string>
#include <vector>

#include "diag.hpp"
#include "material_table.hpp"

namespace mat::detail {

struct EffectModule {
    std::string wgsl;
    int prologue_lines = 0;
    int author_lines = 0;
    std::vector<int> entry_lines;
};

std::string effect_prologue(bool srgb);

using EntryWrapper = std::string (*)(const std::string& entry);

EffectModule compose_module(std::string prologue, const char* author, std::span<const char* const> entries,
                            std::span<const EntryWrapper> wrappers);

EffectModule compose_effects(const char* author, std::span<const char* const> entries, bool srgb);

std::vector<const char*> effect_entries(const Table& table);

std::string wrapped_entry(const char* entry);

bool has_entry(const char* wgsl, const char* entry);

ShaderDiag locate(ShaderDiag diag, const EffectModule& module);

} // namespace mat::detail
