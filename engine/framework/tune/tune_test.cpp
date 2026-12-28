#include <cstdio>
#include <cstring>

#include "section_format.hpp"
#include "text_fields.hpp"
#include "tune.hpp"

namespace {

using namespace framework::tune;
constexpr std::string_view KEYS[] = {"speed", "jump"};
constexpr std::string_view TEXT =
    " # tuning\r\n"
    "speed\t| \t2.50 \t| 0..5 step .5 | Travel speed  \r\n"
    "jump | -1 | -2..2 step 1 | Vertical boost";

int failures = 0;
void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("tune: FAIL: %s\n", what);
    ++failures;
}

void text() {
    Settings out;
    Error error;
    check(parse(TEXT, KEYS, out, error), "valid input with CRLF and final line without LF");
    if (out.size() != 2) return;
    const Setting* speed = find(out, "speed");
    check(speed && speed->value.raw == 5 * fix32::ONE / 2 && speed->description == "Travel speed",
          "rows are keyed and decimal is fixed point");
    check(out[0].key == "jump" && find(out, "missing") == nullptr, "rows are sorted");

    struct Bad { std::string_view input; uint32_t line; const char* message; };
    constexpr Bad cases[] = {
        {"\njump | 0 | 0..1 step 1 |\nunknown | 0 | 0..1 step 1 |", 3, "schema"},
        {"jump | 0 | 0..1 step 1 |\njump | 0 | 0..1 step 1 |", 2, "duplicate"},
        {"jump | 0 | 0..1 step 1 |\n", 2, "missing key 'speed'"},
        {"Jump | 0 | 0..1 step 1 |", 1, "expected key"},
        {"jump | 0 | 0..1 step 1 | x | y", 1, "expected key"},
        {"jump | 0 | 0..1 step 1 | x # y", 1, "unexpected character"},
        {"jump | 0 | 0..1 step1 |", 1, "invalid decimal"},
        {"jump | 0 | 0.1 step 1 |", 1, "invalid decimal"},
        {"jump | 0 | 1..0 step 1 |", 1, "min exceeds"},
        {"jump | 0 | 0..1 step 0.0000001 |", 1, "step must"},
        {"jump | -1 | 0..1 step 1 |", 1, "outside"},
        {"jump | .25 | 0..1 step .5 |", 1, "off the step grid"},
        {"jump | 32768 | 0..1 step 1 |", 1, "invalid decimal"},
    };
    for (const auto& bad : cases) {
        check(!parse(bad.input, KEYS, out, error) && error.line == bad.line &&
                  error.message.find(bad.message) != std::string::npos, bad.message);
        check(out.size() == 2 && find(out, "speed") != nullptr, "invalid input keeps previous settings");
    }
    constexpr std::string_view duplicate[] = {"jump", "jump"};
    constexpr std::string_view invalid[] = {"a.b"};
    check(!parse(TEXT, duplicate, out, error) && error.message.find("duplicate") != error.message.npos,
          "duplicate schema entries refused");
    check(!parse(TEXT, invalid, out, error), "invalid schema key refused");
    check(!parse(TEXT, {}, out, error), "empty schema refused");
    std::string nul(TEXT);
    nul[5] = '\0';
    check(!parse(nul, KEYS, out, error) && error.line == 1, "embedded NUL refused even in comment");
}

void decimal_and_edit() {
    constexpr int32_t WHOLES[] = {INT32_MIN, -fix32::ONE, 0, INT32_MAX - (fix32::ONE - 1)};
    for (int32_t whole : WHOLES) {
        bool exact = true;
        for (int32_t i = 0; i < fix32::ONE; ++i) {
            const auto v = fix32::from_raw(whole + i);
            fix32 restored;
            exact = exact && framework::core::parse_fix_full_range(format_value(v), restored) && restored == v;
        }
        check(exact, "all fractional residues round-trip for this signed whole part");
    }

    Settings rows;
    Error error;
    constexpr std::string_view span =
        "speed | 32767.999985 | -32768..32767.999985 step .000015 | all Q16.16\n"
        "jump | 0 | -32768..32767 step 32767 | off grid";
    check(!parse(span, KEYS, rows, error) && error.line == 2, "wide range validates without overflowing");
    const std::string extremes = std::string(span.substr(0, span.find('\n'))) + "\njump | -32768 | -32768..0 step 1 |";
    check(parse(extremes, KEYS, rows, error) && find(rows, "speed")->value.raw == INT32_MAX &&
              find(rows, "jump")->value.raw == INT32_MIN, "both endpoints parse");

    std::string edited;
    std::string expected(TEXT);
    expected.replace(expected.find("2.50"), 4, "3");
    check(edit_value(TEXT, KEYS, "speed", fix32::from_int(3), edited, error) && edited == expected,
          "replace only the numeric token");
    check(!edit_value(TEXT, KEYS, "speed", fix32::from_raw(1), edited, error) &&
              error.line == 2 && edited == expected, "invalid edit keeps the previous output");
    check(edit_value(TEXT, KEYS, "speed", fix32::from_raw(5 * fix32::ONE / 2), edited, error) && edited == TEXT,
          "unchanged numeric value keeps its original spelling");
}

void section() {
    Error error;
    Settings rows;
    std::vector<uint8_t> bytes, reordered;
    check(bake(TEXT, KEYS, bytes, error), "bake");
    constexpr std::string_view reverse[] = {"jump", "speed"};
    constexpr std::string_view reordered_text =
        "jump | -1 | -2..2 step 1 | Vertical boost\n"
        "speed | 2.5 | 0..5 step 0.5 | Travel speed\n";
    check(bake(reordered_text, reverse, reordered, error) && reordered == bytes, "canonical bake order");
    if (bytes.size() < 72) return;
    check(open(bytes, reverse, rows, error) && rows.size() == 2 && rows[0].key == "jump" &&
              rows[0].value == fix32::from_int(-1), "validate and reopen baked rows");
    constexpr std::string_view wrong[] = {"jump", "other"};
    check(!open(bytes, wrong, rows, error) && rows.size() == 2, "mismatched schema preserves output");
    check(!open(std::span{bytes}.subspan(1), KEYS, rows, error), "misaligned payload");
    check(!open(std::span{bytes}.first(bytes.size() - 1), KEYS, rows, error), "truncated payload");
    auto bad = bytes;
    bad.push_back(0);
    check(!open(bad, KEYS, rows, error), "trailing bytes");
    bad = bytes;
    bad[4] = 2;
    check(!open(bad, KEYS, rows, error), "wrong version");
    bad = bytes;
    constexpr std::size_t first_row = sizeof(framework::core::SectionHeader);
    // First key is at pool offset one. Offset two points into that key.
    bad[first_row] = 2;
    check(!open(bad, KEYS, rows, error), "interior string offset");
    bad = bytes;
    const int32_t zero = 0;
    std::memcpy(bad.data() + first_row + 20, &zero, sizeof(zero));
    check(!open(bad, KEYS, rows, error), "bad baked step");
}

} // namespace

int main() {
    text();
    decimal_and_edit();
    section();
    std::printf("tune: %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
