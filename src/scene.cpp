#include <cassert>
#include <rift/scene.hpp>

namespace rift {
void Scene::reset() {
    count_ = 0;
    error_ = Error::ok;
    sorted_ = true;
}
void Scene::add(Sprite sprite) {
    if (error_ != Error::ok) {
        return;
    }
    if (count_ == sprite_limit) {
        error_ = Error::sprite_overflow;
        return;
    }
    if (!valid(sprite.destination) || !(sprite.ground_y >= -524288 && sprite.ground_y < 524288)) {
        error_ = Error::geometry;
        return;
    }
    // Convert only after checking range, including NaN. Bias the signed fields
    // before packing so ordinary unsigned comparisons preserve their order.
    const uint32_t layer = uint32_t(int(sprite.layer) + 128);
    const uint32_t depth = uint32_t(int32_t(std::floor(sprite.ground_y * 16)) + 8388608);
    assert(depth < (1u << 24));
    const uint32_t key = (layer << 24) | depth;
    if (count_ && order_[count_ - 1].key > key) {
        sorted_ = false;
    }
    sprites_[count_] = {sprite.destination, sprite.image, sprite.tint};
    order_[count_] = {key, uint16_t(count_), false};
    ++count_;
}
void Scene::add(Sprite sprite, Pose pose) {
    if (error_ != Error::ok) {
        return;
    }
    if (!pose.valid()) {
        error_ = Error::geometry;
        return;
    }
    add(sprite);
    if (error_ == Error::ok && !pose.identity()) {
        assert(count_ > 0 && count_ <= sprite_limit);
        order_[count_ - 1].transformed = true;
        poses_[count_ - 1] = pose;
    }
}
void Scene::sort() {
    if (sorted_) {
        return;
    }
    if (count_ <= 32) {
        for (size_t i = 1; i < count_; ++i) {
            const Entry e = order_[i];
            size_t j = i;
            while (j && order_[j - 1].key > e.key) {
                order_[j] = order_[j - 1];
                --j;
            }
            order_[j] = e;
        }
    } else {
        // Four stable, fixed-work radix passes. No comparison sort or recursion.
        for (unsigned shift = 0; shift < 32; shift += 8) {
            auto& from = (shift % 16 == 0) ? order_ : scratch_;
            auto& to = (shift % 16 == 0) ? scratch_ : order_;
            std::array<uint16_t, 256> offsets{};
            const auto digit = [shift](Entry e) { return uint8_t(e.key >> shift); };
            for (size_t i = 0; i < count_; ++i) {
                ++offsets[digit(from[i])];
            }
            uint16_t next = 0;
            for (auto& offset : offsets) {
                const uint16_t n = offset;
                offset = next;
                next = uint16_t(next + n);
            }
            assert(next == count_);
            for (size_t i = 0; i < count_; ++i) {
                const auto slot = offsets[digit(from[i])]++;
                assert(slot < count_);
                to[slot] = from[i];
            }
        }
    }
    sorted_ = true;
}
void Scene::paint(Ui& ui) {
    if (error_ != Error::ok) {
        return ui.reject(error_);
    }
    sort();
    for (size_t i = 0; i < count_; ++i) {
        const auto entry = order_[i];
        const Visual& s = sprites_[entry.index];
        if (entry.transformed) {
            ui.sprite(s.destination, s.image, poses_[entry.index], s.tint);
        } else {
            ui.image(s.destination, s.image, s.tint);
        }
    }
}
} // namespace rift
