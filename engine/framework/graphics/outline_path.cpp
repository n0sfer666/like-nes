#include <string>

#include "outline.hpp"
#include "text_fields.hpp"

namespace framework::graphics::outline {
namespace {

bool digit(char c) { return c >= '0' && c <= '9'; }

uint32_t numbers_of(char command) {
    switch (command) {
    case 'M':
    case 'L': return 2;
    case 'H':
    case 'V': return 1;
    case 'Q': return 4;
    case 'C': return 6;
    default: return 0;
    }
}

struct Reader {
    std::string_view d;
    uint32_t line = 0;
    std::size_t column = 0;
    std::string& error;
    std::size_t at = 0;

    bool fail(std::size_t where, const std::string& message) {
        error = std::to_string(line) + ":" + std::to_string(column + where) + ": " + message;
        return false;
    }

    void skip() {
        while (at < d.size() && (d[at] == ' ' || d[at] == '\t' || d[at] == '\r')) ++at;
    }

    bool separator() {
        skip();
        if (at == d.size() || d[at] != ',') return true;
        ++at;
        skip();
        return number_next() || fail(at, "expected a number");
    }

    std::string_view digits() {
        const std::size_t from = at;
        while (at < d.size() && digit(d[at])) ++at;
        return d.substr(from, at - from);
    }

    bool number_next() const {
        return at < d.size() && (digit(d[at]) || d[at] == '-' || d[at] == '+' || d[at] == '.');
    }

    bool exponent(int64_t& out) {
        if (at >= d.size() || (d[at] != 'e' && d[at] != 'E')) return true;
        ++at;
        const bool negative = at < d.size() && d[at] == '-';
        if (at < d.size() && (d[at] == '-' || d[at] == '+')) ++at;
        const std::string_view text = digits();
        if (text.empty()) return false;
        for (const char c : text)
            if (out < 100000) out = out * 10 + (c - '0');
        if (negative) out = -out;
        return true;
    }

    bool number(int64_t& out) {
        const std::size_t from = at;
        if (!number_next()) return fail(from, "expected a number");
        const bool negative = d[at] == '-';
        if (d[at] == '-' || d[at] == '+') ++at;
        const std::string_view whole = digits();
        std::string_view part;
        if (at < d.size() && d[at] == '.') {
            ++at;
            part = digits();
        }
        int64_t power = 0;
        fix32 value;
        if ((whole.empty() && part.empty()) || !exponent(power)) return fail(from, "this is not a number");
        if (!core::fix_from_decimal(negative, whole, part, power, value))
            return fail(from, "coordinates run from -32767 to 32767");
        out = value.raw;
        return true;
    }
};

struct Pen {
    Pt now;
    Contour open;
    bool drawing = false;

    void add(const Curve& c, uint32_t line) {
        if (!drawing) {
            open = Contour{{}, now, line, true};
            drawing = true;
        }
        open.curves.push_back(c);
        now = c.p[c.order];
    }

    void finish(bool closed, std::vector<Contour>& out) {
        open.closed = closed;
        out.push_back(std::move(open));
        drawing = false;
    }
};

Curve curve_of(char command, Pt now, const int64_t (&v)[6]) {
    if (command == 'H') return {{now, {v[0], now.y}, {}, {}}, 1};
    if (command == 'V') return {{now, {now.x, v[0]}, {}, {}}, 1};
    if (command == 'Q') return {{now, {v[0], v[1]}, {v[2], v[3]}, {}}, 2};
    if (command == 'C') return {{now, {v[0], v[1]}, {v[2], v[3]}, {v[4], v[5]}}, 3};
    return {{now, {v[0], v[1]}, {}, {}}, 1};
}

std::string unknown(char c) {
    const std::string known = "; the known ones are M L H V C Q Z";
    if (c >= 'a' && c <= 'z' && std::string_view("mlhvcqz").find(c) != std::string_view::npos)
        return std::string("relative command '") + c + "' is not supported, use absolute coordinates" + known;
    if (c < ' ' || c > '~') return "unexpected byte" + known;
    return std::string("path command '") + c + "' is not supported" + known;
}

} // namespace

bool read_path(std::string_view d, uint32_t line, std::size_t column, Ends ends, std::vector<Contour>& out,
               std::string& error) {
    Reader r{d, line, column, error};
    Pen pen;
    bool placed = false;
    r.skip();
    if (r.at == d.size()) return r.fail(0, "the path is empty");
    while (r.at < d.size()) {
        const std::size_t from = r.at;
        char command = d[r.at++];
        if (command == 'Z') {
            if (!pen.drawing) return r.fail(from, "Z closes nothing");
            pen.now = pen.open.start;
            pen.finish(true, out);
            r.skip();
            continue;
        }
        const uint32_t wanted = numbers_of(command);
        if (wanted == 0) return r.fail(from, unknown(command));
        if (command != 'M' && !placed) return r.fail(from, "the path must start with M");
        if (command == 'M' && pen.drawing) {
            if (ends == Ends::Closed) return r.fail(from, "the contour before this M is not closed with Z");
            pen.finish(false, out);
        }
        r.skip();
        do {
            int64_t v[6] = {};
            for (uint32_t i = 0; i < wanted; ++i) {
                if (!r.number(v[i]) || !r.separator()) return false;
            }
            if (command == 'M') {
                pen.now = {v[0], v[1]};
                placed = true;
                command = 'L';
            } else {
                pen.add(curve_of(command, pen.now, v), line);
            }
        } while (r.number_next());
    }
    if (pen.drawing && ends == Ends::Closed) return r.fail(d.size(), "the last contour is not closed with Z");
    if (pen.drawing) pen.finish(false, out);
    if (out.empty()) return r.fail(0, "the path draws no contour");
    return true;
}

} // namespace framework::graphics::outline
