#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

RibbonStyle dashed(const RibbonDash& dash, RibbonCap cap = RibbonCap::Butt) {
    RibbonStyle s = wide();
    s.dash = dash;
    s.cap = cap;
    return s;
}

const RibbonShape& last(const Frame& f) { return f.list.shapes().back(); }

bool lies(const RibbonShape& r, float length, float period, float shift) {
    return near(r.dash[0], length) && near(r.dash[1], period) && near(r.dash[2], shift);
}

void test_refusals() {
    Frame f;
    const RibbonDash broken[] = {{-1, 4, 0},   {NONE, 4, 0}, {ENDLESS, 4, 0}, {4, -1, 0},          {4, NONE, 0},
                                 {4, ENDLESS, 0}, {4, 4, NONE}, {4, 4, ENDLESS}, {3e38f, 3e38f, 0}, {4, 0, NONE}};
    uint32_t count = 0;
    for (const RibbonDash& d : broken) check(!f.push(CORNER, dashed(d)) && f.list.rejected() == ++count, "a broken dash is refused");
    check(f.untouched() && f.list.dropped() == 0, "a refusal leaves no trace");
}

void test_plain() {
    Frame f;
    check(f.push(CORNER) && last(f).dash[1] == 0, "a ribbon is whole unless told");
    check(f.push(CORNER, dashed({6, 0, 2})) && last(f).dash[1] == 0, "a dash without a gap is a whole ribbon");
    const std::size_t before = f.list.shapes().size();
    check(f.push(CORNER, dashed({0, 6})) && f.list.shapes().size() == before && f.list.rejected() == 0,
          "a dot without a cap draws nothing");
    check(f.push(CORNER, dashed({0, 6}, RibbonCap::Round)) && lies(last(f), 0, 6, 0), "a dot with a round cap is drawn");
}

void test_shift() {
    Frame f(64, 8);
    const struct {
        float shift, want;
    } cases[] = {{0, 0}, {3, 3}, {10, 0}, {23, 3}, {-3, 7}, {-23, 7}};
    for (const auto& c : cases)
        check(f.push(CORNER, dashed({6, 4, c.shift})) && lies(last(f), 6, 10, c.want), "a shift goes round the period");
    check(f.push(CORNER, dashed({6, 4, 3}), {{}, {1, 0}, 2}) && lies(last(f), 6, 10, 3), "a dash stays in units of the ribbon");
}

void test_ring() {
    Frame f(64, 8);
    RibbonStyle s = dashed({6, 5, 5.5f});
    s.closed = true;
    check(f.push(CORNER, s) && near(last(f).length, 120) && lies(last(f), 120 / 11.0f * 6 / 11, 120 / 11.0f, 60 / 11.0f),
          "a ring holds a whole number of dashes");
    s.dash = {300, 100, 200};
    check(f.push(CORNER, s) && lies(last(f), 90, 120, 60), "at least one");
    s.dash = {6, 5, 0};
    s.to = 0.5f;
    check(f.push(CORNER, s) && near(last(f).dash[1], 120 / 11.0f), "a part of a ring keeps the dashes of the ring");
    s.dash = {1e-38f, 1e-38f};
    check(f.push(CORNER, s) && near(last(f).fade, 0.5f), "the finest dashes are still a tone");
    s.dash = {6, 5, 0};
    s.closed = false;
    check(f.push(CORNER, s) && near(last(f).dash[1], 11), "an open ribbon keeps the told length");
}

void test_small() {
    Frame f(64, 16, 16);
    check(f.push(CORNER, dashed({0.25f, 2})) && near(last(f).dash[3], 0.25f), "a dash under a pixel fades");
    check(f.push(CORNER, dashed({0.25f, 2}), {{}, {1, 0}, 2}) && near(last(f).dash[3], 0.5f), "as the screen sees it");
    check(f.push(CORNER, dashed({0.25f, 2}, RibbonCap::Square)) && last(f).dash[3] == 1, "a cap keeps it whole");
    RibbonStyle hard = dashed({0.25f, 2});
    hard.soft = false;
    check(f.push(CORNER, hard) && last(f).dash[3] == 1, "so does a hard edge");
    check(f.push(CORNER, dashed({0.25f, 0.75f})) && last(f).dash[1] == 0 && near(last(f).fade, 0.25f),
          "dashes closer than a pixel melt into one tone");
    hard.dash = {0.25f, 0.75f};
    check(f.push(CORNER, hard) && near(last(f).fade, 0.25f), "with a hard edge too");
    check(f.push(CORNER, dashed({0.25f, 0.75f}), {{}, {1, 0}, 2}) && near(last(f).dash[1], 1) && last(f).fade == 1,
          "a scaled ribbon shows them");
    check(f.push(CORNER, dashed({0.25f, 0.75f}, RibbonCap::Round)) && last(f).dash[1] == 0 && last(f).fade == 1,
          "with caps they touch");
}

} // namespace

int main() {
    std::printf("ribbon dash: refusals, shift, rings and small dashes\n");
    test_refusals();
    test_plain();
    test_shift();
    test_ring();
    test_small();
    return verdict("render-ribbon-dash");
}
