#pragma once
#include "page.hpp"
#include "spells.hpp"
#include <rift/fx/library/catalog.hpp>
#include <rift/ui.hpp>

namespace reader {
// The site is a client of the same public FX sampler as Starfall. Each page
// owns one small model. Only visible examples request animation frames.
class Playground final {
  public:
    static float height(Demo kind, float width);
    static rift::Point wand(rift::Rect r, float scale);
    static void cover(rift::Ui& ui, rift::Rect r, float scale, const Spells& history);
    static constexpr const char* check_ids[]{"trace.duration", "trace.wait", "trace.run"};
    static float check_height(float w) { return w < 510 ? 305.f : 198.f; }
    void check(rift::Ui& ui, rift::Rect r) const;
    const char* check_result() const;
    bool can_rewind() const { return can_return_; }
    bool returning() const { return returning_; }
    float trip() const;
    struct Route {
        const char* selected = "";
        bool traveling = false, enabled = false;
        char label[48]{};
    };
    Route route() const;
    void halfway();
    void rewind_trip(bool reduced);
    void open(Demo kind, bool reduced);
    void reduce_motion();
    bool animating() const;
    void advance(uint32_t ms);
    bool intent(std::string_view id, bool reduced);
    void choose(rift::fx::library::Kind effect, bool reduced);
    rift::Rect focus_area(rift::Rect bounds, uint32_t index) const;
    void paint(rift::Ui& ui, rift::Rect bounds, float scale, bool copied) const;
    std::string_view target(uint32_t index) const;
    std::string_view status() const;
    std::string_view effect_id() const;
    int source_x(float width, float scale) const;
    uint32_t time() const { return age_; }
    bool paused() const { return paused_; }
    bool traveling() const { return remaining_ != 0 || returning_; }
    bool code() const { return code_; }
    bool theatre() const { return kind_ == Demo::effects || kind_ == Demo::combat; }

  private:
    void scene(rift::Ui& ui, rift::Rect bounds, float scale, bool copied) const;
    void island(rift::Ui& ui, rift::Rect bounds, float scale) const;
    void controls(rift::Ui& ui, rift::Rect bounds) const;
    Demo kind_ = Demo::none;
    uint32_t choice_ = 0, age_ = 0, wind_ = 0, hold_ = 0;
    bool paused_ = false, code_ = false, disabled_ = false;
    uint32_t origin_ = 1, destination_ = 0, remaining_ = 0, previous_ = 1;
    uint32_t duration_ = 750, wait_ = 749, trip_ms_ = 750;
    bool can_return_ = false, returning_ = false;
    char halfway_status_[64]{};
    enum class Result : uint8_t { ready, arrived, moving, passed };
    Result run_check() const;
    Result result_ = Result::ready;
};
} // namespace reader
