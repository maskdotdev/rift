#include "app.hpp"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <rift/shortcuts.hpp>

namespace ruins {
using namespace rift;

int App::accessible_status(std::span<char> out) const {
    const auto& m = model;
    if (m.page == Page::reward) {
        return std::snprintf(out.data(), out.size(), "You found the sunstone. The gate is open.");
    }
    if (m.page == Page::defeat) {
        return std::snprintf(out.data(), out.size(),
                             "Aster has fallen. Raise Ward before attacking to block the next hit.");
    }
    if (m.page == Page::pack) {
        const auto& item = items[m.selected];
        if (item.group == Group::gear) {
            return std::snprintf(out.data(), out.size(), "%s. %s.%s", item.name, item.effect,
                                 m.equipped == m.selected ? " Equipped." : "");
        }
        return std::snprintf(out.data(), out.size(), "%s. %s. %u left. Health %d. Focus %d.", item.name,
                             item.effect, unsigned(m.counts[m.selected]), m.hero, m.focus);
    }
    if (!m.foe) {
        return std::snprintf(out.data(), out.size(), "Warden defeated. Open the chest.");
    }
    return std::snprintf(out.data(), out.size(),
                         "%sWarden health %d. Aster health %d of 100. Focus %d of 80.%s",
                         m.turns ? "" : "Defeat the Warden. ", m.foe, m.hero, m.focus,
                         m.ward ? " Ward will block the next hit." : "");
}

const char* page_name(Page page) {
    switch (page) {
    case Page::field:
        return "field";
    case Page::pack:
        return "pack";
    case Page::reward:
        return "reward";
    case Page::defeat:
        return "defeat";
    }
    return "invalid";
}

Viewport viewport(int w, int h, Insets inset, float density) {
    if (w <= 0 || h <= 0 || !(density >= .25f && density <= 16)) {
        return {};
    }
    const float width = float(w) - inset.left - inset.right;
    const float height = float(h) - inset.top - inset.bottom;
    // Phone and desktop have different touch and reading distances. Fit the
    // safe interior first, allowing the world to continue under display cutouts.
    const bool narrow = width / density < 980 || height / density < 560;
    const bool portrait = width < height * 1.12f;
    const float design_w = portrait ? 400.f : narrow ? 790.f : 1280.f;
    const float design_h = portrait ? 610.f : narrow ? 372.f : 650.f;
    return Viewport::fit(w, h, inset, std::min(width / design_w, height / design_h));
}

bool Model::active_slot(size_t i) const {
    if (page != Page::field || foe == 0 || hero == 0) {
        return false;
    }
    switch (i) {
    case 0:
        return true;
    case 1:
        return focus >= 24;
    case 2:
        return focus >= 16;
    case 3:
        return !ward;
    case 4:
        return counts[2] > 0 && hero < 100;
    default:
        return false;
    }
}
bool Model::usable() const {
    if (selected >= std::size(items) || !counts[selected]) {
        return false;
    }
    const Item& it = items[selected];
    if (it.group == Group::gear) {
        return equipped != selected;
    }
    if (it.icon == 4 || it.icon == 14) {
        return hero < 100;
    }
    if (it.icon == 9) {
        return !ward;
    }
    return focus < 80;
}
void Model::advance(uint32_t elapsed_ms) {
    effect_ms -= std::min(effect_ms, elapsed_ms);
}

namespace {
void item_action(Model& m, size_t index) {
    const auto& item = items[index];
    if (item.group == Group::gear) {
        m.equipped = uint16_t(index);
        return;
    }
    if (item.icon == 4 || item.icon == 14) {
        m.hero = std::min(100, m.hero + item.power);
    } else if (item.icon == 9) {
        m.ward = true;
    } else {
        m.focus = std::min(80, m.focus + item.power);
    }
    --m.counts[index];
}
void use_skill(Model& m, size_t index) {
    if (!m.active_slot(index)) {
        return;
    }
    m.effect_ms = effect_duration;
    m.last_skill = Skill(index);
    m.last_damage = m.last_return = 0;
    if (index == 3) {
        m.ward = true;
        m.notification = Notice::ward;
        return;
    }
    if (index == 4) {
        item_action(m, 2);
        m.notification = Notice::healed;
        return;
    }
    ++m.turns;
    int damage = items[m.equipped].power;
    if (index == 0) {
        damage += 16;
        m.focus = std::min(80, m.focus + 12);
    } else if (index == 1) {
        damage += 36;
        m.focus -= 24;
    } else {
        damage += 22;
        m.focus -= 16;
    }
    m.last_damage = std::min(m.foe, damage);
    m.foe -= m.last_damage;
    if (!m.foe) {
        m.notification = Notice::opened;
        return;
    }
    const int counter = m.ward ? 0 : index == 2 ? 5 : 15;
    m.last_return = std::min(counter, m.hero);
    m.hero -= m.last_return;
    m.notification = m.ward ? Notice::blocked : index == 2 ? Notice::slowed : Notice::none;
    m.ward = false;
    if (!m.hero) {
        m.page = Page::defeat;
    }
}
} // namespace

void Model::act(std::string_view key) {
    if (page == Page::reward || page == Page::defeat) {
        if (key == "run.again") {
            *this = {};
        }
        return;
    }
    if (page == Page::pack) {
        if (key == "pack.close") {
            page = Page::field;
        } else if (key == "pack.use") {
            if (usable()) {
                item_action(*this, selected);
            }
        } else {
            for (size_t i = 0; i < std::size(tab_keys); ++i) {
                if (key != tab_keys[i]) {
                    continue;
                }
                filter = Group(i);
                for (size_t j = 0; j < std::size(items); ++j) {
                    if (filter == Group::all || filter == items[j].group) {
                        selected = uint16_t(j);
                        break;
                    }
                }
                return;
            }
            for (size_t i = 0; i < std::size(items); ++i) {
                if (key == items[i].key && (filter == Group::all || filter == items[i].group)) {
                    selected = uint16_t(i);
                }
            }
        }
        return;
    }
    if (key == "pack.open") {
        page = Page::pack;
    } else if (key == "enemy") {
        use_skill(*this, 0);
    } else if (key == "chest" && foe == 0) {
        page = Page::reward;
    } else {
        for (size_t i = 0; i < std::size(slot_keys); ++i) {
            if (key == slot_keys[i]) {
                use_skill(*this, i);
            }
        }
    }
}
void App::intent(Name name) {
    if (!name) {
        return;
    }
    const Page old = model.page;
    const bool pad = ui.navigation();
    model.act(name.view());
    if (old == model.page) {
        return;
    }
    ui.cancel();
    if (!pad) {
        return;
    }
    if (model.page == Page::pack) {
        focus_after_ = items[model.selected].key;
    } else if (old == Page::pack) {
        // The pack has one opener. It remains the return target across a reload.
        focus_after_ = "pack.open";
    } else {
        focus_after_ = model.page == Page::field ? "act.strike" : "run.again";
    }
}
bool App::shortcut(std::string_view key) {
    return activate(*this, key, ContactPolicy::cancel);
}
bool App::shortcut(Shortcut key) {
    static constexpr auto field = [] {
        Shortcuts keys{.menu = "pack.open"};
        static_assert(std::size(slot_keys) <= shortcut_digits);
        std::copy_n(slot_keys, std::size(slot_keys), keys.digits.begin());
        return keys;
    }();
    static constexpr Shortcuts pack{.back = "pack.close", .menu = "pack.close"};
    return route_shortcut(*this, key, model.page == Page::pack ? pack : field, ContactPolicy::cancel);
}
bool App::expect(std::string_view property, std::string_view value) const {
    if (property == "page") {
        return value == page_name(model.page);
    }
    if (property == "equipped") {
        return value == items[model.equipped].key;
    }
    if (property == "effect") {
        return value == model.effect();
    }
    if (value.empty()) {
        return false;
    }
    int n;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), n);
    if (error != std::errc{} || end != value.data() + value.size()) {
        return false;
    }
    if (property == "remaining") {
        return n == int(model.effect_ms);
    }
    if (property == "hero") {
        return n == model.hero;
    }
    if (property == "foe") {
        return n == model.foe;
    }
    if (property == "turns") {
        return n == model.turns;
    }
    if (property == "energy") {
        return n == model.focus;
    }
    if (property == "count") {
        return n == model.counts[model.selected];
    }
    return false;
}
bool App::back() {
    if (model.page == Page::pack) {
        return shortcut("pack.close");
    }
    return false;
}

void paint(App& app, Viewport view);

Error App::render(Viewport v) {
    constexpr Image white{1, {1440.f / 2048, 480.f / 512, 1.f / 2048, 1.f / 512}};
    const auto status = compose(ui, v, 2, white, [&]() { paint(*this, v); }, focus_after_);
    if (status == Error::ok) {
        focus_after_ = {};
    }
    return status;
}
} // namespace ruins
