#pragma once
// The showcase reader uses the same identifiers and peak poses as Starfall.
#include <rift/fx/library/catalog.hpp>

namespace starfall {
namespace lib = rift::fx::library;
using lib::Kind;
using lib::Pack;
struct Tab {
    const char* id;
    const char* title;
    Kind first;
    uint32_t count;
};
inline constexpr Tab tabs[]{{"pack.combat", "Combat", Kind::slash, 7},
                            {"pack.elemental", "Elemental", Kind::inferno, 9},
                            {"pack.projectiles", "Projectiles", Kind::arrow, 9},
                            {"pack.environment", "Environment", Kind::rain, 9},
                            {"pack.status", "Status", Kind::ward, 9},
                            {"pack.rewards", "Rewards", Kind::level, 7}};
struct Move {
    const char* id;
    uint32_t peak;
};
inline constexpr Move moves[]{
    {"fx.slash", 179},   {"fx.impact", 128},   {"fx.critical", 223},  {"fx.block", 212},
    {"fx.dodge", 160},   {"fx.heal", 372},     {"fx.miss", 128},      {"fx.inferno", 601},
    {"fx.thunder", 407}, {"fx.glacier", 621},  {"fx.venom", 712},     {"fx.radiance", 684},
    {"fx.eclipse", 782}, {"fx.tide", 649},     {"fx.rupture", 604},   {"fx.cyclone", 605},
    {"fx.arrow", 304},   {"fx.fireball", 430}, {"fx.missile", 441},   {"fx.lance", 374},
    {"fx.chain", 271},   {"fx.disc", 311},     {"fx.volley", 509},    {"fx.meteor", 538},
    {"fx.blink", 352},   {"fx.rain", 814},     {"fx.storm", 1043},    {"fx.snow", 1557},
    {"fx.fog", 1810},    {"fx.wind", 642},     {"fx.waterfall", 467}, {"fx.fireflies", 1167},
    {"fx.petals", 1290}, {"fx.aurora", 1918},  {"fx.ward", 615},      {"fx.burning", 437},
    {"fx.frozen", 515},  {"fx.stun", 593},     {"fx.bleed", 172},     {"fx.regen", 432},
    {"fx.haste", 927},   {"fx.bind", 615},     {"fx.suspend", 691},   {"fx.level", 746},
    {"fx.beacon", 556},  {"fx.rarity", 726},   {"fx.forge", 714},     {"fx.coins", 630},
    {"fx.xp", 658},      {"fx.revive", 882}};
static_assert([] {
    size_t index = 0;
    for (size_t i = 0; i < std::size(tabs); ++i) {
        if (size_t(tabs[i].first) != index) {
            return false;
        }
        for (size_t j = 0; j < tabs[i].count; ++j, ++index) {
            const auto& e = lib::catalog[index];
            if (size_t(e.pack) != i || moves[index].peak >= e.time.end_ms) {
                return false;
            }
        }
    }
    return index == lib::catalog.size() && index == std::size(moves);
}());
} // namespace starfall
