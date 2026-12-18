#include "app.hpp"

namespace ruins {
void App::save(rift::reload::Writer& out) const {
    const auto& m = model;
    out.write(uint32_t(m.page));
    out.write(uint32_t(m.filter));
    out.write(m.selected);
    out.write(m.equipped);
    out.write(uint32_t(m.hero));
    out.write(uint32_t(m.focus));
    out.write(uint32_t(m.foe));
    out.write(uint32_t(m.turns));
    for (auto n : m.counts) {
        out.write(n);
    }
    out.write(m.ward ? 1u : 0u);
    out.write(uint32_t(m.last_damage));
    out.write(uint32_t(m.last_return));
    out.write(m.effect_ms);
    out.write(uint32_t(m.notification));
    out.write(uint32_t(m.last_skill));
}
namespace {
bool decode(Model& model, rift::reload::Reader& in, bool has_skill) {
    Model m;
    m.page = Page(in.read(uint32_t(Page::defeat)));
    m.filter = Group(in.read(uint32_t(Group::supplies)));
    m.selected = uint16_t(in.read(std::size(items) - 1));
    m.equipped = uint16_t(in.read(std::size(items) - 1));
    m.hero = int(in.read(100));
    m.focus = int(in.read(80));
    m.foe = int(in.read(180));
    m.turns = int(in.read(180));
    for (auto& n : m.counts) {
        n = uint8_t(in.read(n));
    }
    m.ward = in.read(1) != 0;
    m.last_damage = int(in.read(180));
    m.last_return = int(in.read(100));
    m.effect_ms = in.read(effect_duration);
    m.notification = Notice(in.read(uint32_t(Notice::slowed)));
    if (has_skill) {
        m.last_skill = Skill(in.read(uint32_t(Skill::tonic)));
    } else {
        // The old packet has damage but cannot identify the originating skill.
        m.effect_ms = 0;
    }
    if (!in.done() || items[m.equipped].group != Group::gear || !m.counts[m.equipped] ||
        (m.filter != Group::all && items[m.selected].group != m.filter) ||
        (m.page == Page::defeat) != (m.hero == 0) || (m.page == Page::reward && m.foe != 0)) {
        return false;
    }
    model = m;
    return true;
}
} // namespace

bool App::restore(rift::reload::Reader& in) {
    return decode(model, in, true);
}
bool App::migrate(uint32_t schema, rift::reload::Reader& in) {
    return schema == 1 && decode(model, in, false);
}
} // namespace ruins
