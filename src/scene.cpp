#include "trig.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstring>
#include <rift/scene.hpp>

namespace rift {
namespace {
inline void prefetch_read(const void* ptr) {
#if defined(__GNUC__) || defined(__clang__)
    __builtin_prefetch(ptr, 0, 1);
#else
    (void)ptr;
#endif
}

template <size_t Buckets> void prefix_sum(uint16_t (&hist)[Buckets], size_t expected) {
    uint16_t next = 0;
    for (size_t b = 0; b < Buckets; ++b) {
        const uint16_t c = hist[b];
        hist[b] = next;
        next = uint16_t(next + c);
    }
    assert(next == expected);
    (void)expected;
}
} // namespace

void Scene::materialize() {
    if (in_scratch_) {
        std::memcpy(order_.data(), scratch_.data(), count_ * sizeof(Entry));
        in_scratch_ = false;
        if (count_) {
            last_key_ = order_[count_ - 1].key;
        }
    }
}

void Scene::sort() {
    if (sorted_) {
        return;
    }
    const size_t n = count_;
    if (n <= 32) {
        for (size_t i = 1; i < n; ++i) {
            const Entry e = order_[i];
            size_t j = i;
            while (j && order_[j - 1].key > e.key) {
                order_[j] = order_[j - 1];
                --j;
            }
            order_[j] = e;
        }
        last_key_ = order_[n - 1].key;
        in_scratch_ = false;
        sorted_ = true;
        return;
    }
    const uint32_t min_depth = min_depth_;
    const uint32_t min_layer = min_layer_;
    const uint32_t depth_span = max_depth_ - min_depth;
    const uint32_t layer_span = max_layer_ - min_layer;
    const unsigned depth_bits = depth_span ? unsigned(std::bit_width(depth_span)) : 0u;
    const unsigned layer_bits = layer_span ? unsigned(std::bit_width(layer_span)) : 0u;
    const unsigned total_bits = depth_bits + layer_bits;
    const Entry* src = order_.data();
    Entry* dst = scratch_.data();
    const bool single_layer = (layer_bits == 0);
    const uint32_t base_key = (min_layer << 24) | min_depth;
    const auto pack = [=](uint32_t k) -> uint32_t {
        if (single_layer) {
            return k - base_key;
        }
        return (((k >> 24) - min_layer) << depth_bits) | ((k & 0x00ffffffu) - min_depth);
    };

    if (total_bits <= 8) {
        uint16_t hist[256]{};
        for (size_t i = 0; i < n; ++i) {
            ++hist[pack(src[i].key)];
        }
        prefix_sum(hist, n);
        for (size_t i = 0; i < n; ++i) {
            const Entry e = src[i];
            dst[hist[pack(e.key)]++] = e;
        }
        in_scratch_ = true;
    } else if (total_bits <= 16) {
        uint16_t h0[256]{}, h1[256]{};
        if (single_layer) {
            for (size_t i = 0; i < n; ++i) {
                const uint32_t pk = src[i].key - base_key;
                ++h0[pk & 0xffu];
                ++h1[pk >> 8];
            }
            prefix_sum(h0, n);
            prefix_sum(h1, n);
            for (size_t i = 0; i < n; ++i) {
                const Entry e = src[i];
                dst[h0[(e.key - base_key) & 0xffu]++] = e;
            }
            for (size_t i = 0; i < n; ++i) {
                const Entry e = dst[i];
                order_[h1[(e.key - base_key) >> 8]++] = e;
            }
        } else {
            for (size_t i = 0; i < n; ++i) {
                const uint32_t k = src[i].key;
                const uint32_t pk =
                    (((k >> 24) - min_layer) << depth_bits) | ((k & 0x00ffffffu) - min_depth);
                ++h0[pk & 0xffu];
                ++h1[pk >> 8];
            }
            prefix_sum(h0, n);
            prefix_sum(h1, n);
            for (size_t i = 0; i < n; ++i) {
                const Entry e = src[i];
                const uint32_t pk = (((e.key >> 24) - min_layer) << depth_bits) |
                                    ((e.key & 0x00ffffffu) - min_depth);
                dst[h0[pk & 0xffu]++] = e;
            }
            for (size_t i = 0; i < n; ++i) {
                const Entry e = dst[i];
                const uint32_t pk = (((e.key >> 24) - min_layer) << depth_bits) |
                                    ((e.key & 0x00ffffffu) - min_depth);
                order_[h1[pk >> 8]++] = e;
            }
        }
        in_scratch_ = false;
    } else if (total_bits <= 22) {
        uint16_t h0[2048]{}, h1[2048]{};
        for (size_t i = 0; i < n; ++i) {
            const uint32_t pk = pack(src[i].key);
            ++h0[pk & 0x7ffu];
            ++h1[pk >> 11];
        }
        prefix_sum(h0, n);
        prefix_sum(h1, n);
        for (size_t i = 0; i < n; ++i) {
            const Entry e = src[i];
            dst[h0[pack(e.key) & 0x7ffu]++] = e;
        }
        for (size_t i = 0; i < n; ++i) {
            const Entry e = dst[i];
            order_[h1[pack(e.key) >> 11]++] = e;
        }
        in_scratch_ = false;
    } else {
        uint16_t h0[2048]{}, h1[2048]{}, h2[1024]{};
        for (size_t i = 0; i < n; ++i) {
            const uint32_t pk = pack(src[i].key);
            ++h0[pk & 0x7ffu];
            ++h1[(pk >> 11) & 0x7ffu];
            ++h2[pk >> 22];
        }
        prefix_sum(h0, n);
        prefix_sum(h1, n);
        prefix_sum(h2, n);
        for (size_t i = 0; i < n; ++i) {
            const Entry e = src[i];
            dst[h0[pack(e.key) & 0x7ffu]++] = e;
        }
        for (size_t i = 0; i < n; ++i) {
            const Entry e = dst[i];
            order_[h1[(pack(e.key) >> 11) & 0x7ffu]++] = e;
        }
        for (size_t i = 0; i < n; ++i) {
            const Entry e = order_[i];
            dst[h2[pack(e.key) >> 22]++] = e;
        }
        in_scratch_ = true;
    }
    last_key_ = (in_scratch_ ? scratch_[n - 1].key : order_[n - 1].key);
    sorted_ = true;
}

void Scene::paint(Ui& ui) {
    if (error_ != Error::ok) [[unlikely]] {
        return ui.reject(error_);
    }
    const size_t n = count_;
    if (n == 0) {
        return;
    }
    if (!ui.ready()) [[unlikely]] {
        return;
    }
    sort();
    const Entry* const entries = in_scratch_ ? scratch_.data() : order_.data();
    const Visual* const visuals = sprites_.data();
    if (any_material_) {
        // Keep depth order across shader changes. The normal bulk path below
        // also handles an entire scene drawn under a single MaterialScope.
        const auto inherited = ui.active_material();
        for (size_t i = 0; i < n; ++i) {
            const Entry& e = entries[i];
            const Visual& s = visuals[e.index];
            ui.use_material(e.material ? e.material : inherited);
            if (e.transformed) {
                ui.sprite(s.destination, s.image, poses_[e.index], s.tint);
            } else {
                ui.image(s.destination, s.image, s.tint);
            }
        }
        ui.use_material(inherited);
        return;
    }
    Ui::Bank& bank = *ui.back_;
    Quad* const quads = bank.quads.data();
    uint32_t qcount = bank.quad_count;
    uint32_t culled = bank.culled;
    const uint16_t pages = ui.pages_;
    const float clip_x0 = ui.active_clip_.x;
    const float clip_y0 = ui.active_clip_.y;
    const float clip_x1 = ui.active_clip_right_;
    const float clip_y1 = ui.active_clip_bottom_;
    Batch* batch = ui.active_batch_;
    uint16_t active_page = ui.active_page_;
    uint32_t batch_added = 0;

    auto switch_batch = [&](uint16_t page) -> bool {
        if (batch) {
            batch->count += batch_added;
            batch_added = 0;
        }
        bank.quad_count = qcount;
        bank.culled = culled;
        if (!ui.acquire_batch(page)) {
            return false;
        }
        batch = ui.active_batch_;
        active_page = ui.active_page_;
        return true;
    };

    if (!any_transformed_) {
        for (size_t i = 0; i < n; ++i) {
            if (i + 8 < n) {
                prefetch_read(&visuals[entries[i + 8].index]);
            }
            const Visual& s = visuals[entries[i].index];
            if (!Ui::valid_image(s.image, pages)) [[unlikely]] {
                if (batch) {
                    batch->count += batch_added;
                }
                bank.quad_count = qcount;
                bank.culled = culled;
                return ui.reject(Error::texture);
            }
            const float x = s.destination.x;
            const float y = s.destination.y;
            const float right = x + s.destination.w;
            const float base = y + s.destination.h;
            const float cx0 = x > clip_x0 ? x : clip_x0;
            const float cy0 = y > clip_y0 ? y : clip_y0;
            const float cx1 = right < clip_x1 ? right : clip_x1;
            const float cy1 = base < clip_y1 ? base : clip_y1;
            if (!(int(cx1 > cx0) & int(cy1 > cy0)) || !s.tint.a) [[unlikely]] {
                ++culled;
                continue;
            }
            if (qcount == quad_limit || active_page != s.image.page) [[unlikely]] {
                if (!switch_batch(s.image.page)) {
                    return;
                }
            }
            Quad& dst = quads[qcount++];
            dst.xy[0] = {x, y};
            dst.xy[1] = {right, y};
            dst.xy[2] = {right, base};
            dst.xy[3] = {x, base};
            dst.uv = s.image.uv;
            dst.top = s.tint;
            dst.bottom = s.tint;
            ++batch_added;
        }
    } else {
        const Pose* const poses = poses_.data();
        auto emit_transformed = [&](const Visual& s, const Pose& pose, float sn, float cs) -> bool {
            const Rect area = s.destination;
            const float dx = area.w * pose.pivot.x, dy = area.h * pose.pivot.y;
            const float px = area.x + dx, py = area.y + dy;
            // Branchless flip via IEEE-754 sign bit XOR (avoids XMM branch mispredictions).
            const uint32_t fx = uint32_t(pose.flip_x) << 31;
            const uint32_t fy = uint32_t(pose.flip_y) << 31;
            const float cs_x = std::bit_cast<float>(std::bit_cast<uint32_t>(cs) ^ fx);
            const float sn_x = std::bit_cast<float>(std::bit_cast<uint32_t>(sn) ^ fx);
            const float cs_y = std::bit_cast<float>(std::bit_cast<uint32_t>(cs) ^ fy);
            const float sn_y = std::bit_cast<float>(std::bit_cast<uint32_t>(sn) ^ fy);
            const float x0 = -dx, x1 = area.w - dx;
            const float y0 = -dy, y1 = area.h - dy;
            const float cx0 = cs_x * x0, cx1 = cs_x * x1, sx0 = sn_x * x0, sx1 = sn_x * x1;
            const float cy0 = cs_y * y0, cy1 = cs_y * y1, sy0 = sn_y * y0, sy1 = sn_y * y1;
            const Point p0{px + cx0 - sy0, py + sx0 + cy0};
            const Point p1{px + cx1 - sy0, py + sx1 + cy0};
            const Point p2{px + cx1 - sy1, py + sx1 + cy1};
            const Point p3{px + cx0 - sy1, py + sx0 + cy1};
            const bool ok =
                (int(valid(p0)) & int(valid(p1)) & int(valid(p2)) & int(valid(p3))) != 0;
            if (!ok) [[unlikely]] {
                if (batch) {
                    batch->count += batch_added;
                }
                bank.quad_count = qcount;
                bank.culled = culled;
                ui.reject(Error::geometry);
                return false;
            }
            const float cx_lo = cx0 < cx1 ? cx0 : cx1;
            const float cx_hi = cx0 > cx1 ? cx0 : cx1;
            const float sy_lo = sy0 < sy1 ? sy0 : sy1;
            const float sy_hi = sy0 > sy1 ? sy0 : sy1;
            const float sx_lo = sx0 < sx1 ? sx0 : sx1;
            const float sx_hi = sx0 > sx1 ? sx0 : sx1;
            const float cy_lo = cy0 < cy1 ? cy0 : cy1;
            const float cy_hi = cy0 > cy1 ? cy0 : cy1;
            const float min_x = px + cx_lo - sy_hi;
            const float max_x = px + cx_hi - sy_lo;
            const float min_y = py + sx_lo + cy_lo;
            const float max_y = py + sx_hi + cy_hi;
            const float bx0 = min_x > clip_x0 ? min_x : clip_x0;
            const float by0 = min_y > clip_y0 ? min_y : clip_y0;
            const float bx1 = max_x < clip_x1 ? max_x : clip_x1;
            const float by1 = max_y < clip_y1 ? max_y : clip_y1;
            if (!(int(bx1 > bx0) & int(by1 > by0)) || !s.tint.a) [[unlikely]] {
                ++culled;
                return true;
            }
            if (qcount == quad_limit || active_page != s.image.page) [[unlikely]] {
                if (!switch_batch(s.image.page)) {
                    return false;
                }
            }
            Quad& dst = quads[qcount++];
            dst.xy[0] = p0;
            dst.xy[1] = p1;
            dst.xy[2] = p2;
            dst.xy[3] = p3;
            dst.uv = s.image.uv;
            dst.top = s.tint;
            dst.bottom = s.tint;
            ++batch_added;
            return true;
        };
        auto emit_plain = [&](const Visual& s) -> bool {
            const Rect area = s.destination;
            const float x = area.x, y = area.y, right = x + area.w, base = y + area.h;
            const float cx0 = x > clip_x0 ? x : clip_x0;
            const float cy0 = y > clip_y0 ? y : clip_y0;
            const float cx1 = right < clip_x1 ? right : clip_x1;
            const float cy1 = base < clip_y1 ? base : clip_y1;
            if (!(int(cx1 > cx0) & int(cy1 > cy0)) || !s.tint.a) [[unlikely]] {
                ++culled;
                return true;
            }
            if (qcount == quad_limit || active_page != s.image.page) [[unlikely]] {
                if (!switch_batch(s.image.page)) {
                    return false;
                }
            }
            Quad& dst = quads[qcount++];
            dst.xy[0] = {x, y};
            dst.xy[1] = {right, y};
            dst.xy[2] = {right, base};
            dst.xy[3] = {x, base};
            dst.uv = s.image.uv;
            dst.top = s.tint;
            dst.bottom = s.tint;
            ++batch_added;
            return true;
        };
        size_t i = 0;
#if defined(__SSE2__)
        for (; i + 4 <= n; i += 4) {
            const Entry e0 = entries[i], e1 = entries[i + 1];
            const Entry e2 = entries[i + 2], e3 = entries[i + 3];
            if (i + 12 <= n) {
                for (size_t k = 0; k < 4; ++k) {
                    const uint16_t p_idx = entries[i + 8 + k].index;
                    prefetch_read(&visuals[p_idx]);
                    prefetch_read(&poses[p_idx]);
                }
            }
            if ((int(e0.transformed) & int(e1.transformed) & int(e2.transformed) &
                 int(e3.transformed)) != 0) [[likely]] {
                const Visual& s0 = visuals[e0.index];
                const Visual& s1 = visuals[e1.index];
                const Visual& s2 = visuals[e2.index];
                const Visual& s3 = visuals[e3.index];
                const Pose& pose0 = poses[e0.index];
                const Pose& pose1 = poses[e1.index];
                const Pose& pose2 = poses[e2.index];
                const Pose& pose3 = poses[e3.index];
                const float rads[4]{pose0.radians, pose1.radians, pose2.radians, pose3.radians};
                float sns[4], css[4];
                detail::fast_sincosf4(rads, sns, css);
                const Visual* const sv[4]{&s0, &s1, &s2, &s3};
                const Pose* const pv[4]{&pose0, &pose1, &pose2, &pose3};
                for (int k = 0; k < 4; ++k) {
                    if (!Ui::valid_image(sv[k]->image, pages)) [[unlikely]] {
                        if (batch) {
                            batch->count += batch_added;
                        }
                        bank.quad_count = qcount;
                        bank.culled = culled;
                        return ui.reject(Error::texture);
                    }
                    if (sv[k]->destination.empty()) [[unlikely]] {
                        if (!emit_plain(*sv[k])) {
                            return;
                        }
                    } else if (!emit_transformed(*sv[k], *pv[k], sns[k], css[k])) {
                        return;
                    }
                }
                continue;
            }
            for (size_t k = 0; k < 4; ++k) {
                const Entry entry = entries[i + k];
                const Visual& s = visuals[entry.index];
                if (!Ui::valid_image(s.image, pages)) [[unlikely]] {
                    if (batch) {
                        batch->count += batch_added;
                    }
                    bank.quad_count = qcount;
                    bank.culled = culled;
                    return ui.reject(Error::texture);
                }
                if (!entry.transformed || s.destination.empty()) {
                    if (!emit_plain(s)) {
                        return;
                    }
                    continue;
                }
                const Pose& pose = poses[entry.index];
                float sn = 0.f, cs = 1.f;
                if (pose.radians != 0.f) {
                    detail::fast_sincosf(pose.radians, sn, cs);
                }
                if (!emit_transformed(s, pose, sn, cs)) {
                    return;
                }
            }
        }
#endif
        for (; i < n; ++i) {
            if (i + 8 < n) {
                const uint16_t p_idx = entries[i + 8].index;
                prefetch_read(&visuals[p_idx]);
                prefetch_read(&poses[p_idx]);
            }
            const Entry entry = entries[i];
            const Visual& s = visuals[entry.index];
            if (!Ui::valid_image(s.image, pages)) [[unlikely]] {
                if (batch) {
                    batch->count += batch_added;
                }
                bank.quad_count = qcount;
                bank.culled = culled;
                return ui.reject(Error::texture);
            }
            if (!entry.transformed || s.destination.empty()) {
                if (!emit_plain(s)) {
                    return;
                }
                continue;
            }
            const Pose& pose = poses[entry.index];
            float sn = 0.f, cs = 1.f;
            if (pose.radians != 0.f) {
                detail::fast_sincosf(pose.radians, sn, cs);
            }
            if (!emit_transformed(s, pose, sn, cs)) {
                return;
            }
        }
    }
    if (batch) {
        batch->count += batch_added;
    }
    bank.quad_count = qcount;
    bank.culled = culled;
}
} // namespace rift
