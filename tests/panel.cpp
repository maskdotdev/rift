#include "allocations.hpp"
#include <rift/panel.hpp>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using namespace rift;
using namespace rift::panel;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "panel failure %d: %s\n", __LINE__, #test); std::abort(); } } while (0)

// A read-only card. Short screens can put two values on a line. A local
// Details link and a return link exist only when the details are available.
constexpr Contract roles{.fields = 3, .links = 2, .facts = 2, .required = 1};
constexpr std::uint8_t content = 255;
constexpr auto fixture = std::to_array<std::uint8_t>({
    'R','P','N','L', 1,2,6,8,
    // page row role target share require forbid
    0,0,0,content,2,0,0,
    0,0,1,content,1,1,0,
    0,1,1,content,1,0,1,
    0,2,0,1,1,2,0,
    1,0,2,content,1,2,0,
    1,1,1,0,1,2,0,
});
constexpr Rect area{17, 7, 308, 150};
constexpr auto measure = [](Item item, float) {
    return item.link() ? 44.f : item.id == 1 ? 30.f : 24.f;
};

void testPanel() {
    Program p;
    CHECK(!p.layout(area, 0, 0, measure));
    CHECK(!p.follow(0, 0, 0));
    CHECK(p.load(fixture, roles));
    const auto before = allocations;
    auto plain = p.layout(area, 0, 0, measure);
    CHECK(plain && plain->size() == 2 && plain->height() == 60);
    CHECK(((*plain)[1].box == Rect{17,37,308,30}));
    CHECK(!p.follow(0,0,0) && !p.layout(area,1,0,measure));
    CHECK(p.fields(0,0) == 3 && p.fields(1,0) == 0 && p.fields(1,2) == 4 && p.fields(0,4) == 0);
    auto side = p.layout(area,0,3,measure);
    CHECK(side && side->size() == 3 && side->height() == 80);
    CHECK(((*side)[0].box == Rect{17,7,200,30}));
    CHECK(((*side)[1].box == Rect{225,7,100,30}));
    CHECK(((*side)[2].box == Rect{17,43,308,44}));
    CHECK((*side)[2].item.link() && (*side)[2].item.id == 0);
    CHECK(p.follow(0,3,0) == 1 && p.follow(1,3,1) == 0);
    CHECK(!p.follow(1,3,0) && !p.follow(0,3,1));
    CHECK(!p.follow(0,4,0) && !p.follow(2,3,0));
    CHECK(!p.layout(area,2,1,measure) && !p.layout(area,0,4,measure));
    CHECK(!p.layout({0,0,308,79},0,3,measure));
    CHECK(!p.layout({0,0,43,150},0,2,measure));
    CHECK(!p.layout({0,0,8,150},0,1,measure));
    CHECK(!p.layout(area,0,3,[](Item, float) { return 43.f; }));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!p.layout({nan,0,308,150},0,3,measure));
    CHECK(!p.layout(area,0,3,[&](Item, float) { return nan; }));
    CHECK(!p.layout(area,0,1,[](Item, float) { return -1.f; }));
    CHECK(!p.layout(area,0,1,[](Item, float) { return std::numeric_limits<float>::infinity(); }));
    CHECK(!p.layout({0,coordinate_limit,308,150},0,0,measure));
    CHECK(!p.layout({coordinate_limit,0,308,150},0,1,measure));
    CHECK(allocations == before);
    // A failed load must leave the last good panel and its routes intact.
    for (std::size_t n=0; n<fixture.size(); ++n) CHECK(!p.load(std::span(fixture).first(n),roles));
    auto reject = [&](size_t i, std::uint8_t value) {
        auto bad = fixture;
        bad[i] = value;
        CHECK(!p.load(bad, roles));
        CHECK(p.follow(0,3,0) == 1 && p.layout(area,0,3,measure));
    };
    reject(0,'x'); reject(4,2); reject(5,0); reject(5,5); reject(6,25); reject(7,25);
    reject(8,1); reject(9,1); reject(10,3); reject(11,0); reject(12,0); reject(12,9);
    reject(13,4); reject(13,1); // unknown fact, or required content can disappear
    reject(15+2,0); reject(15+6,1); // duplicate field or contradictory predicates
    reject(22+1,2); reject(22+6,0); // row skipped, or collision for just one fact combination
    reject(29+2,2); reject(29+3,2); reject(29+5,0); // forged role, page or dead destination
    reject(43+3,1); reject(43+6,1); // self link, missing return on a reachable page
    CHECK(!p.load(fixture, Contract{.fields=17}));
    CHECK(!p.load(fixture, Contract{.fields=3, .links=2, .facts=5}));
    CHECK(!p.load(fixture, Contract{.fields=3, .links=2, .facts=2, .required=8}));
    CHECK(p.follow(0,3,0) == 1);
    CHECK(allocations == before);
}

void boundaries() {
    // All four pages, the highest IDs, every fact and exactly 24 cells.
    std::array<Byte, 8 + 7 * 25> bytes{'R','P','N','L',1,4,0,0};
    std::size_t used = 8;
    auto cell = [&](Byte page, Byte row, Byte id, Byte target, Byte when = 0) {
        for (auto v : {page, row, id, target, Byte(1), when, Byte(0)}) bytes[used++] = v;
    };
    for (Byte id = 0; id < 15; ++id) cell(0,0,id == 14 ? 15 : id,content);
    for (Byte page = 1; page <= 3; ++page) cell(0,page,page,page,8);
    for (Byte page = 1; page <= 3; ++page) {
        cell(page,0,15,content);
        cell(page,1,15,0);
    }
    CHECK(used == 176);
    Program program;
    const auto before = allocations;
    constexpr Contract bound{16,16,4,0x8000};
    CHECK(program.load(std::span(bytes).first(used),bound));
    CHECK(program.fields(0,15) == 0xbfff);
    for (Byte page = 1; page <= 3; ++page) {
        CHECK(program.follow(0,15,page) == page && program.follow(page,15,15) == 0);
        CHECK(!program.follow(0,7,page) && !program.follow(page,7,15));
        CHECK(!program.layout(area,page,7,measure) && program.layout(area,page,8,measure));
    }
    auto layout = program.layout({0,0,150,162},0,15,measure);
    CHECK(layout && layout->size() == 18 && layout->height() == 162);
    CHECK(!program.layout({0,0,150,161},0,15,measure));
    CHECK(!program.layout(area,0,16,measure));
    cell(3,2,14,content);
    CHECK(!program.load(bytes,bound));
    CHECK(program.follow(0,15,3) == 3);
    // A link cannot acquire a different destination when its predicate
    // changes. Neither route overlaps, and all pages have valid returns.
    bytes[8 + 7 * 16 + 2] = 1;
    bytes[8 + 7 * 16 + 5] = 0;
    bytes[8 + 7 * 16 + 6] = 8;
    CHECK(!program.load(std::span(bytes).first(176),bound));
    CHECK(program.follow(0,15,2) == 2 && !program.follow(0,7,2));
    CHECK(allocations == before);
}
} // namespace

int main() { testPanel(); boundaries(); std::puts("panel: ok"); }
