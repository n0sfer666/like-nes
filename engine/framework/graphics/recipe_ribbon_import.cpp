#include "recipe_ribbon_import.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "recipe_fields.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

constexpr float DEFAULT_MITER = 4;
constexpr std::array<std::string_view, 3> JOINS{"miter", "bevel", "round"};
constexpr std::array<std::string_view, 3> CAPS{"butt", "square", "round"};
constexpr std::array<std::string_view, 2> ALONGS{"visible", "whole"};

bool choice(std::span<const std::string_view> known, const std::string& text, uint32_t& out) {
    const auto at = std::ranges::find(known, text);
    out = static_cast<uint32_t>(at - known.begin());
    return at != known.end();
}

bool number(const std::string& text, float& out) { return numbers(text, {&out, 1}); }

bool width(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() != 2) return refuse(why, "width takes 1 field: <units>");
    if (!number(f[1], out.width) || out.width <= 0)
        return refuse(why, "width '" + f[1] + "' is not a positive number up to 32767");
    if (out.miter == 0) out.miter = DEFAULT_MITER;
    return true;
}

bool join(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() < 2 || !choice(JOINS, f[1], out.join))
        return refuse(why, "join '" + (f.size() < 2 ? "" : f[1]) + "' is not known, use miter, bevel or round");
    out.miter = DEFAULT_MITER;
    const bool miter = out.join == static_cast<uint32_t>(RecipeJoin::Miter);
    if (f.size() == 2) return true;
    if (!miter || f.size() != 3) return refuse(why, "join takes miter|<limit>, bevel or round");
    if (number(f[2], out.miter) && out.miter >= 1) return true;
    return refuse(why, "miter limit '" + f[2] + "' is not a number from 1 to 32767");
}

bool cap(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() != 2) return refuse(why, "cap takes 1 field: butt, square or round");
    return choice(CAPS, f[1], out.cap) || refuse(why, "cap '" + f[1] + "' is not known, use butt, square or round");
}

bool stop(const std::string& text, RecipeStop& out, std::string& why) {
    const std::size_t comma = text.find(',');
    const std::size_t second = comma == std::string::npos ? comma : text.find(',', comma + 1);
    float pair[2] = {};
    if (!numbers(text.substr(0, second), pair) || pair[0] < 0 || pair[0] > 1 || pair[1] < 0)
        return refuse(why, "stop '" + text + "' is not <place from 0 to 1>,<share of the width>, then maybe a colour");
    out = {pair[0], pair[1], 0xffffffffu};
    return second == std::string::npos || colour(core::trim(text.substr(second + 1)), out.rgba, why);
}

bool profile(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() < 3 || f.size() > 2 + MAX_RECIPE_STOPS)
        return refuse(why, "profile takes visible or whole and 1 to 4 stops: profile|<visible or whole>|<place,share>|...");
    if (!choice(ALONGS, f[1], out.along)) return refuse(why, "profile '" + f[1] + "' is not known, use visible or whole");
    bool visible = false;
    for (std::size_t i = 2; i < f.size(); ++i) {
        RecipeStop& s = out.stops[out.stop_count];
        if (!stop(f[i], s, why)) return false;
        if (out.stop_count != 0 && s.at < out.stops[out.stop_count - 1].at)
            return refuse(why, "stop '" + f[i] + "' lies before the one it follows");
        visible = visible || s.width > 0;
        ++out.stop_count;
    }
    return visible || refuse(why, "every stop of the profile has no width");
}

bool dash(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() != 4 && f.size() != 5)
        return refuse(why, "pattern dash takes a dash, a gap and maybe a shift: pattern|dash|<units>|<units>|<units>");
    if (!number(f[2], out.dash.length) || out.dash.length < 0)
        return refuse(why, "dash '" + f[2] + "' is not a number from 0 to 32767");
    if (!number(f[3], out.dash.gap) || out.dash.gap <= 0)
        return refuse(why, "gap '" + f[3] + "' is not a positive number up to 32767");
    if (f.size() == 4 || number(f[4], out.dash.shift)) return true;
    return refuse(why, "shift '" + f[4] + "' is not a number from -32767 to 32767");
}

bool texture(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() > 3) return refuse(why, "pattern texture takes maybe a repeat: pattern|texture|<units>");
    out.texture.along_path = 1;
    if (f.size() == 2 || (number(f[2], out.texture.repeat) && out.texture.repeat > 0)) return true;
    return refuse(why, "repeat '" + f[2] + "' is not a positive number up to 32767");
}

bool pattern(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() > 1 && f[1] == "dash") return dash(f, out, why);
    if (f.size() > 1 && f[1] == "texture") return texture(f, out, why);
    return refuse(why, "pattern '" + (f.size() < 2 ? "" : f[1]) + "' is not known, use dash or texture");
}

bool overlap(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f.size() != 2) return refuse(why, "overlap takes 1 field: once");
    out.once = f[1] == "once" ? 1 : 0;
    return out.once != 0 || refuse(why, "overlap '" + f[1] + "' is not known, use once");
}

} // namespace

bool ribbon_option(const std::string& record) {
    return record == "width" || record == "join" || record == "cap" || record == "profile" ||
           record == "pattern" || record == "overlap";
}

bool read_ribbon_option(const std::vector<std::string>& f, RecipeRibbon& out, std::string& why) {
    if (f[0] == "width") return width(f, out, why);
    if (f[0] == "join") return join(f, out, why);
    if (f[0] == "cap") return cap(f, out, why);
    if (f[0] == "pattern") return pattern(f, out, why);
    if (f[0] == "overlap") return overlap(f, out, why);
    return profile(f, out, why);
}

bool dots_seen(const RecipeRibbon& ribbon) {
    return ribbon.dash.gap == 0 || ribbon.dash.length > 0 || ribbon.cap != static_cast<uint32_t>(RecipeCap::Butt);
}

} // namespace framework::graphics
