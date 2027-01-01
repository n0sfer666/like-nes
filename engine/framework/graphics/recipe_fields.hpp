#pragma once
#include <cstdint>
#include <span>
#include <string>

namespace framework::graphics {

bool refuse(std::string& why, const std::string& message);
bool named(const std::string& what, const std::string& name, std::string& why);
bool colour(const std::string& text, uint32_t& out, std::string& why);
bool numbers(const std::string& text, std::span<float> out);

} // namespace framework::graphics
