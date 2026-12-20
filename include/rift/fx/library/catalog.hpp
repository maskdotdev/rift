#pragma once
// Lightweight descriptions. Including this file does not install any samplers.
#include <rift/fx/combat/types.hpp>
#include <rift/fx/motion.hpp>
#include <string_view>

namespace rift::fx::library {
enum class Pack : uint8_t { combat, elemental, projectiles, environment, status, rewards };
enum class Kind : uint8_t {
    slash,
    impact,
    critical,
    block,
    dodge,
    heal,
    miss,
    inferno,
    thunder,
    glacier,
    venom,
    radiance,
    eclipse,
    tide,
    rupture,
    cyclone,
    arrow,
    fireball,
    missile,
    lance,
    chain,
    disc,
    volley,
    meteor,
    blink,
    rain,
    storm,
    snow,
    fog,
    wind,
    waterfall,
    fireflies,
    petals,
    aurora,
    ward,
    burning,
    frozen,
    stun,
    bleed,
    regen,
    haste,
    bind,
    suspend,
    level,
    beacon,
    rarity,
    forge,
    coins,
    xp,
    revive,
    count
};
enum class Surface : uint8_t { none, stone, water, meadow, snow };
inline constexpr size_t full_marks = 1024, compact_marks = 144;
inline constexpr int source_limit = 192;
struct Entry {
    Kind kind;
    Pack pack;
    std::string_view name;
    Timing time;
    Palette palette;
    bool loop = false;
};
namespace colors {
inline constexpr Palette fire{0x71103d, 0xc11931, 0xff411b, 0xff9821, 0xffed62, 0xfffee9};
inline constexpr Palette gold{0x8a2832, 0xd25b1e, 0xff9e1d, 0xffd43c, 0xfff697, 0xfffef3};
inline constexpr Palette frost{0x293ba2, 0x1862dc, 0x12c4ff, 0x52f6ff, 0xc1ffff, 0xffffff};
inline constexpr Palette poison{0x31165e, 0x435310, 0x66b51c, 0xbcf92b, 0xeaff8b, 0xfffee3};
inline constexpr Palette light{0x783c83, 0xd87959, 0xffbd32, 0xffdf68, 0xfff8ca, 0xffffff};
inline constexpr Palette abyss{0x120f37, 0x411484, 0x7c2dfe, 0xcc66ff, 0xffb2ef, 0xfff6ff};
inline constexpr Palette deep{0x142377, 0x193edf, 0x138dfa, 0x14ebff, 0x86fff4, 0xffffff};
inline constexpr Palette earth{0x411d37, 0x763349, 0xae4e3a, 0xe88437, 0xffc15c, 0xfff3ba};
inline constexpr Palette wind{0x0d3d70, 0x086682, 0x3eb4ac, 0x70efc1, 0xcfffcf, 0xffffff};
inline constexpr Palette silver{0x263367, 0x495384, 0x6d90c3, 0xb3daf2, 0xc9efff, 0xf4fffe};
inline constexpr Palette ember{0x4f1033, 0xb10849, 0xe51631, 0xff4f30, 0xffb54e, 0xfff8de};
inline constexpr Palette willow{0x09473e, 0x067547, 0x35b942, 0x89ec5a, 0xe3ff93, 0xffffda};
inline constexpr Palette cherry{0x64196d, 0xc73282, 0xf966a0, 0xff96ae, 0xffdbc5, 0xfffff4};
} // namespace colors
namespace detail {
constexpr Entry duel(Kind k, std::string_view name) {
    const auto m = static_cast<::rift::fx::combat::Kind>(k);
    return {k, Pack::combat, name, ::rift::fx::combat::timing(m), ::rift::fx::combat::natural(m)};
}
constexpr Entry repeat(Kind k, Pack p, std::string_view name, uint32_t period, Palette colors) {
    return {k, p, name, {0, 0, period}, colors, true};
}
} // namespace detail
inline constexpr std::array<Entry, size_t(Kind::count)> catalog{
    {detail::duel(Kind::slash, "Slash"),
     detail::duel(Kind::impact, "Impact"),
     detail::duel(Kind::critical, "Critical"),
     detail::duel(Kind::block, "Block"),
     detail::duel(Kind::dodge, "Dodge"),
     detail::duel(Kind::heal, "Heal"),
     detail::duel(Kind::miss, "Miss"),
     {Kind::inferno, Pack::elemental, "Inferno", {318, 660, 1380}, colors::fire},
     {Kind::thunder, Pack::elemental, "Thunder", {336, 620, 1150}, electric},
     {Kind::glacier, Pack::elemental, "Glacier", {310, 820, 1500}, colors::frost},
     {Kind::venom, Pack::elemental, "Venom", {354, 810, 1600}, colors::poison},
     {Kind::radiance, Pack::elemental, "Radiance", {412, 860, 1610}, colors::light},
     {Kind::eclipse, Pack::elemental, "Eclipse", {400, 1030, 1710}, colors::abyss},
     {Kind::tide, Pack::elemental, "Tide", {330, 790, 1440}, colors::deep},
     {Kind::rupture, Pack::elemental, "Rupture", {302, 680, 1300}, colors::earth},
     {Kind::cyclone, Pack::elemental, "Cyclone", {297, 930, 1580}, colors::wind},
     {Kind::arrow, Pack::projectiles, "Arrow", {440, 565, 910}, colors::gold},
     {Kind::fireball, Pack::projectiles, "Fireball", {615, 818, 1260}, colors::fire},
     {Kind::missile, Pack::projectiles, "Missile", {680, 825, 1240}, violet},
     {Kind::lance, Pack::projectiles, "Ice lance", {526, 688, 1220}, colors::frost},
     {Kind::chain, Pack::projectiles, "Chain", {256, 522, 980}, electric},
     {Kind::disc, Pack::projectiles, "Sun disc", {530, 648, 1180}, colors::light},
     {Kind::volley, Pack::projectiles, "Volley", {726, 980, 1360}, colors::willow},
     {Kind::meteor, Pack::projectiles, "Meteor", {816, 1040, 1620}, colors::ember},
     {Kind::blink, Pack::projectiles, "Blink", {474, 720, 1070}, jade},
     detail::repeat(Kind::rain, Pack::environment, "Rain", 2400, colors::silver),
     detail::repeat(Kind::storm, Pack::environment, "Storm", 4800, electric),
     detail::repeat(Kind::snow, Pack::environment, "Snow", 4800, colors::frost),
     detail::repeat(Kind::fog, Pack::environment, "Fog", 9600, colors::silver),
     detail::repeat(Kind::wind, Pack::environment, "Wind", 4800, colors::wind),
     detail::repeat(Kind::waterfall, Pack::environment, "Waterfall", 2400, colors::deep),
     detail::repeat(Kind::fireflies, Pack::environment, "Fireflies", 4800, colors::willow),
     detail::repeat(Kind::petals, Pack::environment, "Petals", 6400, colors::cherry),
     detail::repeat(Kind::aurora, Pack::environment, "Aurora", 9600, jade),
     detail::repeat(Kind::ward, Pack::status, "Ward", 2400, electric),
     detail::repeat(Kind::burning, Pack::status, "Burning", 1600, colors::fire),
     detail::repeat(Kind::frozen, Pack::status, "Frozen", 2400, colors::frost),
     detail::repeat(Kind::stun, Pack::status, "Stun", 1600, colors::gold),
     detail::repeat(Kind::bleed, Pack::status, "Bleed", 1600, colors::ember),
     detail::repeat(Kind::regen, Pack::status, "Regen", 2400, jade),
     detail::repeat(Kind::haste, Pack::status, "Haste", 1600, colors::wind),
     detail::repeat(Kind::bind, Pack::status, "Bind", 2400, colors::willow),
     detail::repeat(Kind::suspend, Pack::status, "Suspend", 2400, colors::abyss),
     {Kind::level, Pack::rewards, "Level up", {388, 950, 1900}, colors::gold},
     {Kind::beacon, Pack::rewards, "Loot beam", {210, 1110, 1880}, violet},
     {Kind::rarity, Pack::rewards, "Rarity", {349, 900, 1570}, colors::frost},
     {Kind::forge, Pack::rewards, "Forge", {628, 930, 1610}, colors::fire},
     {Kind::coins, Pack::rewards, "Coins", {216, 930, 1750}, colors::gold},
     {Kind::xp, Pack::rewards, "Experience", {812, 1000, 1600}, jade},
     {Kind::revive, Pack::rewards, "Revive", {484, 1140, 1940}, colors::light}}};
static_assert([] {
    for (size_t i = 0; i < catalog.size(); ++i) {
        const auto& item = catalog[i];
        if (size_t(item.kind) != i || item.time.decay_ms >= item.time.end_ms ||
            (!item.loop && item.time.impact_ms >= item.time.decay_ms)) {
            return false;
        }
    }
    return true;
}());

constexpr const Entry* lookup(Kind k) {
    return size_t(k) < catalog.size() ? &catalog[size_t(k)] : nullptr;
}
// Source coordinates are art pixels relative to the target's feet. Mirroring
// reflects the entire result, including the input points, about x = 0.
struct Cue {
    Kind kind;
    uint32_t age_ms, seed;
    Palette palette;
    int16_t source_x = -110, source_y = -32;
    Surface surface = Surface::none;
    uint8_t intensity = 255;
    bool mirror = false;
};
constexpr Cue cast(Kind k, uint32_t age_ms, uint32_t seed = 1) {
    const auto* def = lookup(k);
    return {k, age_ms, seed, def ? def->palette : Palette{}};
}
constexpr Cue contact(Kind k, uint32_t since_ms, uint32_t seed = 1) {
    const auto* def = lookup(k);
    return cast(
        k, !def || def->loop ? since_ms : def->time.impact_ms + std::min(since_ms, def->time.end_ms),
        seed);
}
constexpr Phase phase(const Cue& c) {
    const auto* e = lookup(c.kind);
    if (!e) {
        return Phase::done;
    }
    if (e->loop) {
        return Phase::sustain;
    }
    return c.age_ms < e->time.impact_ms  ? Phase::gather
           : c.age_ms < e->time.decay_ms ? Phase::impact
           : c.age_ms < e->time.end_ms   ? Phase::decay
                                         : Phase::done;
}
} // namespace rift::fx::library
