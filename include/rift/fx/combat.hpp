#pragma once
// Optional, renderer-independent C++20 combat effects.
#include <rift/fx/combat/paint.hpp>

namespace rift::fx::combat {
// For a multi-target hit, build the common silhouette once and regenerate
// just the foreground sparks per target. Use one group per age, palette,
// facing and budget. All samples borrow storage until the next write.
class Group final {
  public:
    Group(std::span<Mark> storage, Cue cue, Budget budget = {})
        : base_{storage, cue.palette, false, cue.mirror}, kind_(cue.kind), limit_(budget.particles) {
        const auto t = timing(kind_);
        if (!t.end_ms) {
            base_.out.omitted = true;
            return;
        }
        if (cue.age_ms >= t.end_ms) {
            return;
        }
        const auto capacity = std::min(storage.size(), size_t(budget.marks));
        if (capacity < compact_marks) {
            base_.out.omitted = true;
            return;
        }
        base_.small = capacity < full_marks;
        base_.dst = storage.first(base_.small ? compact_marks : full_marks);
        const int ms = int(cue.age_ms) - int(t.impact_ms);
        const float pre = ms < 0 ? float(cue.age_ms) / float(t.impact_ms) : 1.f;
        const float life = ms < 0 ? 0.f : float(ms) / float(t.end_ms - t.impact_ms);
        detail::paint(base_, kind_, ms, life, pre);
        if (base_.failed) {
            base_.out = {.marks = {}, .omitted = true};
            return;
        }
        base_.out.body_end = base_.used;
        if (ms >= 0 && base_.opacity > 0) {
            life_ = life;
        }
    }
    // Override the cue seed with the stable seed of this target.
    [[nodiscard]] Sample sample(uint32_t seed) & {
        if (base_.out.omitted) {
            return base_.out;
        }
        auto b = base_;
        if (life_ >= 0) {
            detail::sparks(b, kind_, seed, life_, limit_);
        }
        b.out.marks = b.dst.first(b.used);
        return b.out;
    }

  private:
    detail::Brush base_;
    Kind kind_;
    uint32_t limit_;
    float life_ = -1;
};

// (0,0) is the target's foot. Contact is 22 art pixels higher. Fewer
// than compact_marks slots omit an active cue without writing any marks.
// A finished cue is an ordinary empty sample, even with no storage.
[[nodiscard]] inline Sample sample(std::span<Mark> storage, Cue cue, Budget budget = {}) {
    Group one{storage, cue, budget};
    return one.sample(cue.seed);
}
} // namespace rift::fx::combat
