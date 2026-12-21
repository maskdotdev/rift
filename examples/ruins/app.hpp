#pragma once
#include <rift/client.hpp>
#include <rift/reload.hpp>
#include <rift/scene.hpp>
#include <rift/text.hpp>

namespace ruins {

enum class Page : uint8_t { field, pack, reward, defeat };
enum class Group : uint8_t { all, gear, supplies };
struct Item {
    const char* key;
    const char* name;
    const char* effect;
    int icon;
    Group group;
    int power;
};
inline constexpr Item items[]{
    {"gear.sword", "Sunsteel", "+6 strike damage", 0, Group::gear, 6},
    {"gear.ring", "Oathkeeper", "+9 strike damage", 8, Group::gear, 9},
    {"supply.tonic", "Heart tonic", "Restores 30 health", 4, Group::supplies, 30},
    {"gear.boots", "Gale boots", "+4 strike damage", 5, Group::gear, 4},
    {"gear.bow", "Hollowthorn", "+8 strike damage", 6, Group::gear, 8},
    {"supply.crystal", "Frost shard", "Restores 20 focus", 2, Group::supplies, 20},
    {"gear.staff", "Nightbloom", "+12 strike damage", 7, Group::gear, 12},
    {"gear.cloak", "Veil mantle", "+5 strike damage", 12, Group::gear, 5},
    {"supply.scroll", "Ward scroll", "Blocks the next hit", 9, Group::supplies, 0},
    {"gear.shield", "Verdant aegis", "+7 strike damage", 3, Group::gear, 7},
    {"supply.herb", "Dusk violet", "Restores 15 health", 14, Group::supplies, 15},
    {"supply.star", "Ember star", "Restores 40 focus", 11, Group::supplies, 40},
};
inline constexpr const char* slot_keys[]{"act.strike", "act.ember", "act.frost", "act.ward",
                                         "act.heal"};
inline constexpr const char* slot_labels[]{"Strike", "Ember", "Frost", "Ward", "Tonic"};
inline constexpr const char* tab_keys[]{"tab.all", "tab.gear", "tab.supplies"};

enum class Skill : uint8_t { strike, ember, frost, ward, tonic };
static_assert(size_t(Skill::tonic) + 1 == std::size(slot_keys));
inline constexpr uint32_t effect_duration = 750;

enum class Notice : uint8_t { none, ward, healed, opened, blocked, slowed };
inline constexpr const char* notices[]{"",        "Ward raised", "Health restored", "The gate opens",
                                       "Blocked", "Slowed"};

struct Model {
    Page page = Page::field;
    Group filter = Group::all;
    uint16_t selected = 1, equipped = 0;
    int hero = 86, focus = 68, foe = 180, turns = 0;
    std::array<uint8_t, std::size(items)> counts{1, 1, 3, 1, 1, 2, 1, 1, 1, 1, 4, 1};
    bool ward = false;
    int last_damage = 0, last_return = 0;
    uint32_t effect_ms = 0;
    Skill last_skill = Skill::strike;
    const char* effect() const { return effect_ms ? slot_keys[size_t(last_skill)] : "none"; }
    Notice notification = Notice::none;
    bool active_slot(size_t index) const;
    bool usable() const;
    void act(std::string_view name);
    void advance(uint32_t elapsed_ms);
};

rift::Viewport viewport(int width_px, int height_px, rift::Insets safe_px = {}, float density = 1);

class App final {
  public:
    rift::Ui ui;
    rift::Scene scene;
    Model model;
    static constexpr uint32_t state_schema = 2;
    void save(rift::reload::Writer& writer) const;
    bool restore(rift::reload::Reader& reader);
    bool migrate(uint32_t schema, rift::reload::Reader& reader);
    [[nodiscard]] rift::Error render(rift::Viewport view);
    // Keyboard shortcuts resolve through the same visible controls as the pad.
    bool shortcut(std::string_view key);
    bool shortcut(rift::Shortcut key);
    bool animating() const { return model.effect_ms > 0; }
    bool expect(std::string_view property, std::string_view value) const;
    bool back();
    void advance(uint32_t elapsed_ms) { model.advance(elapsed_ms); }
    void intent(rift::Name name);
    int accessible_status(std::span<char> out) const;

  private:
    std::string_view focus_after_{};
};
const char* page_name(Page page);
} // namespace ruins
