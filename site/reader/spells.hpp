#pragma once
#include <rift/fx/library/catalog.hpp>
#include <rift/ui.hpp>

namespace reader {
namespace lib = rift::fx::library;
enum class Spell : uint8_t { fire, frost, bolt, abyss, rewind, count };
struct Rune {
    const char* id;
    const char* label;
    lib::Kind effect;
    uint32_t color;
};
inline constexpr Rune runes[]{
    {"spell.fire", "Fire", lib::Kind::inferno, 0xff995d},
    {"spell.frost", "Frost", lib::Kind::glacier, 0x80e5ff},
    {"spell.bolt", "Bolt", lib::Kind::thunder, 0xbab2ff},
    {"spell.void", "Void", lib::Kind::eclipse, 0xe19bff},
    {"spell.rewind", "Rewind", lib::Kind::haste, 0x6af6ce},
};
static_assert(std::size(runes) == size_t(Spell::count));
constexpr auto timing(Spell s) {
    return lib::catalog[size_t(runes[size_t(s)].effect)].time;
}

// The source byte and clock drive the whole effect. Drawing at an earlier
// time yields the same spell, arc, ink, debris and letter poses in either
// direction. Scrolling never changes the position of a strike in the article.
class Spells {
  public:
    static constexpr size_t limit = 8;
    enum class Source : uint8_t { margin, wand, rune, word, dial };
    struct Strike {
        rift::Point at;
        uint32_t byte, birth;
        Spell spell;
        bool reduced;
        Source source;
        bool directed;
    };
    struct Pose {
        rift::Point delta{};
        float angle = 0;
        rift::Color ink;
        uint16_t material = 0;
        float strength = 0;
    };
    // The article keeps the original font tile for each letter. Draw only
    // the struck ones between the effect's body and its foreground sparks.
    struct Letter {
        rift::Rect bounds;
        rift::Image image;
        Pose pose;
        uint32_t byte;
    };
    static constexpr size_t letter_limit = 64 * limit;
    void cast(Spell which, rift::Point p, uint32_t byte, bool reduced, Source from = Source::margin,
              bool directed = false);
    void rewind(bool reduced);
    void advance(uint32_t ms);
    void settle();
    void seek(uint32_t ms, size_t inspect = limit);
    void play();
    size_t count() const { return count_; }
    bool full() const { return count_ == limit; }
    bool rewinding() const { return reverse_; }
    bool completed() const { return completed_; }
    bool targeted() const;
    bool animating() const { return reverse_ || (count_ && !paused_ && time_ < end_); }
    uint32_t time() const { return time_; }
    uint32_t end() const { return count_ ? end_ : timing(Spell::fire).end_ms; }
    float progress() const { return float(time_) / float(end()); }
    Spell selected() const {
        const auto* hit = current();
        return hit ? hit->spell : Spell::fire;
    }
    const Strike* current() const;
    lib::Cue sample() const;
    std::span<Strike> strikes() { return {hits_.data(), count_}; }
    std::span<const Strike> strikes() const { return {hits_.data(), count_}; }
    Pose pose(rift::Point p, uint32_t byte, rift::Color ink, float em = 48) const;
    void effects(rift::Ui& ui, rift::Point origin, rift::Rect clip, float scale, rift::Point wand,
                 rift::Rect lesson, rift::Point word, rift::Point dial,
                 std::span<const Letter> letters = {}) const;
    static void sight(rift::Ui& ui, rift::Point at, rift::Point target, Spell spell, rift::Rect clip);
    static void clock(rift::Ui& ui, rift::Point at, float radius, float rotation, rift::Color ink);

  private:
    uint32_t age(const Strike& hit) const {
        return time_ < hit.birth ? 0 : std::min(timing(hit.spell).end_ms, time_ - hit.birth);
    }
    void restored();
    std::array<Strike, limit> hits_{};
    size_t count_ = 0;
    uint32_t time_ = 0, end_ = 0, start_ = 0, elapsed_ = 0;
    bool reverse_ = false, paused_ = false, completed_ = false;
    size_t inspect_ = limit;
};
} // namespace reader
