#pragma once
#include <rift/fx/library/motifs.hpp>
namespace rift::fx::library::projectiles {
struct Position {
    int x = 0, y = 0;
    bool active = false;
};
namespace recipes {
using namespace detail;
inline Position path(const Cue& c, float travel, int lane = 0) {
    int arc = 0, side = 0, offset = 0;
    const int k = scale(1024, travel);
    switch (c.kind) {
    case Kind::arrow:
        arc = 20;
        break;
    case Kind::fireball:
        arc = 13;
        break;
    case Kind::missile:
        arc = 21;
        side = lane * dy(k, 17);
        offset = lane * dx(k, 7);
        break;
    case Kind::disc:
        arc = 28;
        break;
    case Kind::volley:
        arc = 55 + lane * 9;
        break;
    case Kind::meteor:
        arc = 64;
        break;
    case Kind::blink:
        arc = 4;
        break;
    default:
        break;
    }
    const float height = pulse(travel);
    return {mix(c.source_x, 0, travel) + scale(offset, height),
            mix(c.source_y, -22, travel) - scale(arc + side, height), true};
}
inline void shaft(Brush& b, const Palette& p, Position tip, Position prev, bool crystal) {
    const int x = tip.x, y = tip.y;
    const int sx = tip.x - prev.x, sy = tip.y - prev.y;
    const float inv = 1.f / std::sqrt(float(std::max(1, sx * sx + sy * sy)));
    const float ax = (sx || sy) ? float(sx) * inv : 1.f, ay = float(sy) * inv;
    const auto at = [&](int back, int side) {
        return Position{x - scale(back, ax) - scale(side, ay), y - scale(back, ay) + scale(side, ax),
                        true};
    };
    const int length = crystal ? 39 : 29;
    const auto tail = at(length, 0);
    if (!b.small) {
        b.line(tail.x, tail.y, x, y, crystal ? 8 : 4, p.shade, 224);
    }
    b.line(tail.x, tail.y, x, y, crystal ? 5 : 2, p.bright);
    b.line(tail.x, tail.y, x, y, 1, p.core);
    for (int s : {-1, 1}) {
        const auto barb = at(crystal ? 23 : 8, s * (crystal ? 6 : 4)), back = at(crystal ? 34 : 5, 0);
        b.line(x, y, barb.x, barb.y, 2, s == 1 ? p.pale : p.bright);
        if (!b.small) {
            b.line(barb.x, barb.y, back.x, back.y, 2, p.pale);
        }
        const auto feather = at(length + 2, s * 4), notch = at(length - 5, 0);
        b.line(notch.x, notch.y, feather.x, feather.y, 2, p.mid);
    }
    glint(b, x, y, 3, p);
}
// Sample the path backwards. No trail queue, dependence on previous frames
// or interpolation of frames across a teleport.
inline void ribbon(Brush& b, const Frame& f, float t, int lane, int width, int age, int steps) {
    const auto& p = f.p;
    const auto& c = f.cue;
    const int n = b.small ? std::min(steps, 10) : steps;
    Position prev = path(c, t, lane);
    for (int i = 1; i <= n; ++i) {
        const float trail = sat(float(i) / float(n));
        const float at = sat(t - trail * float(age) / float(f.entry.time.impact_ms));
        const auto point = path(c, at, lane);
        const int w = std::max(1, scale(width, 1.f - trail));
        const int alpha = scale(249, 1.f - trail * trail);
        if (!b.small) {
            b.line(prev.x, prev.y, point.x, point.y, w + 3, p.shade, alpha * 3 / 4, 2);
        }
        b.line(prev.x, prev.y, point.x, point.y, w, i > n / 2 ? p.mid : p.bright, alpha, 2);
        if (!b.small) {
            b.line(prev.x, prev.y, point.x, point.y, 1 + w / 3, p.pale, alpha);
        }
        prev = point;
        if (at <= 0.f) {
            break;
        }
    }
}
inline void missile(Brush& b, const Frame& f) {
    const auto& p = f.p;
    for (int lane : {-1, 1, 0}) {
        const auto tip = path(f.cue, f.pre, lane);
        ribbon(b, f, f.pre, lane, lane ? 4 : 7, 232, 18);
        const int radius = lane ? 4 : 7;
        b.glow(tip.x, tip.y, radius * 7, radius * 7, p.mid, 248);
        b.oval(tip.x, tip.y, radius, radius, p.pale, 229);
        b.star(tip.x, tip.y, radius + 2, p.core);
    }
}
inline void project(Brush& b, const Frame& f, Position tip, bool rock) {
    const int x = tip.x, y = tip.y;
    const auto& p = f.p;
    const int r = rock ? 14 : 10;
    ribbon(b, f, f.pre, 0, r * 2 - 3, rock ? 304 : 259, 24);
    b.glow(x, y, r * 7, r * 7, p.mid, 234);
    b.oval(x, y, r + 2, r + 2, p.bright);
    if (rock) {
        b.oval(x, y, r - 1, r - 1, p.rim);
        if (!b.small) {
            for (int i = 0; i < 9; ++i) {
                const int k = i * 454 + f.turn * 2;
                const int u = x + dx(k, 8), v = y + dy(k, 8);
                b.rect(u - 2, v - 2, 6, 5, p.shade);
                b.line(u, v, x + dx(k - 98, 3), y + dy(k - 98, 3), 1, i % 2 ? p.bright : p.pale);
            }
            b.arc(x, y, r, r, 20, 355, 3, p.pale);
            b.arc(x, y, r + 4, r + 4, -180, 418, 1, p.core);
        } else {
            b.star(x, y, 5, p.bright);
        }
    } else {
        b.oval(x + 1, y, r - 1, r - 1, p.pale);
        b.oval(x + 2, y, r - 4, r - 4, p.core);
        if (!b.small) {
            for (int i = 0; i < 4; ++i) {
                const int angle = f.turn * 5 + i * 256;
                b.arc(x, y, r + 4, r + 4, angle, 129, 2, p.pale);
            }
        }
    }
}
inline void disc(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const bool returning = f.t >= 0;
    const float t = returning ? 1.f - f.life : f.pre;
    auto tip = path(f.cue, t);
    if (returning) {
        tip.y += scale(37, pulse(t));
    }
    const int x = tip.x, y = tip.y;
    b.glow(x, y, 69, 69, p.mid, 226);
    if (!b.small) {
        for (int i = 1; i <= 5; ++i) {
            float age = sat(t + (returning ? 1.f : -1.f) * float(i) * .052f);
            auto pos = path(f.cue, age);
            if (returning) {
                pos.y += scale(37, pulse(age));
            }
            b.arc(pos.x, pos.y, 16, 13, f.turn * 4 + i * 86, 741, 2, p.mid, 196 - 32 * i);
        }
    }
    b.arc(x, y, 16, 15, 0, 1024, 3, p.bright);
    b.ring(x, y, 14, 13, p.core);
    for (int i = 0; i < b.n(8, 4); ++i) {
        const int k = f.turn * 7 + i * b.n(128, 256);
        const int u = x + dx(k, 14), v = y + dy(k, 13);
        const int s = x + dx(k + 77, 22), r = y + dy(k + 77, 21);
        b.line(u, v, s, r, 2, p.pale);
        if (!b.small) {
            b.line(s, r, x + dx(k + 106, 15), y + dy(k + 106, 14), 2, p.bright);
        }
    }
    glint(b, x, y, 6, p);
}
inline void blink(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const float t = f.pre;
    for (int i : {0, 1}) {
        const int x = i ? 0 : f.cue.source_x;
        const int y = i ? -22 : f.cue.source_y;
        const int r = 2 + scale(12, i ? out(t) : 1.f - t * t);
        const int h = scale(37, i ? smooth(t) : 1.f - smooth(t));
        if (h < 2) {
            continue;
        }
        b.glow(x, y, r * 5, 91, p.mid, 165);
        b.arc(x, y, r, h, 0, 1024, 2, p.bright, 239);
        b.rect(x - 1, y - h, 3, 2 * h, p.pale, 240);
        if (!b.small) {
            b.arc(x, y, r + 4, h + 5, 356 + i * 196, 642, 1, p.pale, 213);
        }
    }
    const auto center = path(f.cue, t);
    b.glow(center.x, center.y, 46, 74, p.bright, 212);
    for (int i = 0, n = b.particles(45, 10); i < n; ++i) {
        const auto hash = f.hash(i);
        const float at = sat(t + .01f * float(pick(hash, 51) - 25));
        const auto a = path(f.cue, at), d = path(f.cue, sat(at - .14f));
        const int y = pick(hash >> 8, 45) - 22;
        b.line(a.x, a.y + y, d.x, d.y + y, 1 + i % 2, i % 3 ? p.bright : p.core, 197, 3);
    }
}
inline void volley(Brush& b, const Frame& f) {
    const int lanes = b.n(2, 1);
    for (int i = -lanes; i <= lanes; ++i) {
        const int start = std::abs(i) * 75;
        const float t = ramp(f.now, start, int(f.entry.time.impact_ms) + start);
        if (t <= 0.f || f.t - start > 90) {
            continue;
        }
        const auto tip = path(f.cue, t, i);
        const auto prev = path(f.cue, sat(t - .12f), i);
        if (!b.small && i == 0) {
            ribbon(b, f, t, i, 3, 154, 14);
        }
        shaft(b, f.p, tip, prev, false);
    }
}
inline void impact(Brush& b, const Frame& f) {
    const auto& p = f.p;
    const int x = 0, y = -22;
    const int r = mix(9, 39, out(f.life));
    const auto k = f.cue.kind;
    b.glow(x, y, 89, 85, p.mid, 211);
    if (k == Kind::blink) {
        b.ring(0, y, r / 2, 32, p.bright, 199);
        b.rect(-1, y - 34, 3, 68, p.pale, 161);
    } else if (k == Kind::fireball || k == Kind::meteor) {
        for (int i = -1; i <= 1; ++i) {
            flame(b, i * 10, 0, scale((k == Kind::meteor ? 62 : 48) - std::abs(i) * 15, 1.f - f.life),
                  9, i * 16, f.turn * 3 + i * 143, p);
        }
        b.arc(x, -3, r, 4 + r / 6, 0, 512, 2, p.pale);
    } else if (k == Kind::missile || k == Kind::lance) {
        for (int i = 0; i < b.n(7, 4); ++i) {
            const int angle = i * 1024 / b.n(7, 4) + f.turn / 2;
            gem(b, dx(angle, r), y + dy(angle, r), 3, 6, p);
        }
        glint(b, 0, y, 11, p);
    } else {
        glint(b, x, y, 9, p);
        if (k != Kind::disc && !b.small) {
            const int count = k == Kind::volley ? 9 : 5;
            for (int i = 0; i < count; ++i) {
                const int angle = i * 1024 / count;
                b.line(dx(angle, r / 2), y + dy(angle, r / 2), dx(angle, r), y + dy(angle, r), 2,
                       p.pale, 214);
            }
        }
    }
}
inline void paint(Brush& b, const Frame& f) {
    const auto& c = f.cue;
    const auto& p = f.p;
    const auto tip = path(c, f.pre);
    const bool hit = f.t >= 0;
    b.alpha = scale(255, 1.f - smooth(ramp(f.t, int(f.entry.time.decay_ms - f.entry.time.impact_ms),
                                           int(f.entry.time.end_ms - f.entry.time.impact_ms))));
    const auto shadow = c.kind == Kind::disc && hit ? path(c, 1.f - f.life) : tip;
    b.glow(shadow.x, 0, 59, 11, p.mid, hit ? 177 : 101);
    b.ground();
    if (c.kind == Kind::chain && f.t < 316) {
        const auto seed = f.hash(f.now / 68);
        const int w = f.t > 150 ? 1 : 2;
        bolt(b, c.source_x, c.source_y, tip.x, tip.y, w, 14, 12, seed, p, 255);
        if (!b.small) {
            const int k = 8;
            const bool vertical = std::abs(c.source_y - tip.y) > std::abs(c.source_x - tip.x);
            const int delta = pick(noise(seed, k), 25) - 12;
            const int x = c.source_x + (tip.x - c.source_x) * k / 14 + (vertical ? delta : 0);
            const int y = c.source_y + (tip.y - c.source_y) * k / 14 + (vertical ? 0 : delta);
            bolt(b, x, y, x + 23, y - 29, 1, 5, 6, seed + 71, p, 151);
            bolt(b, x, y, x + 12, y + 25, 1, 4, 5, seed + 32, p, 169);
        }
        glint(b, tip.x, tip.y, 9, p);
    } else if (c.kind == Kind::disc) {
        disc(b, f);
    } else if (c.kind == Kind::volley) {
        volley(b, f);
    } else if (!hit) {
        switch (c.kind) {
        case Kind::fireball:
        case Kind::meteor:
            project(b, f, tip, c.kind == Kind::meteor);
            break;
        case Kind::missile:
            missile(b, f);
            break;
        case Kind::blink:
            blink(b, f);
            break;
        default:
            ribbon(b, f, f.pre, 0, c.kind == Kind::lance ? 6 : 3, 258, 21);
            shaft(b, p, tip, path(c, sat(f.pre - .13f)), c.kind == Kind::lance);
        }
    }
    if (hit && (c.kind != Kind::disc || f.t < 225) && c.kind != Kind::chain) {
        impact(b, f);
    }
    b.body();
    if (hit) {
        scatter(b, f, 0, -22, 26, 6, 47, 19, f.life);
    } else {
        const int count = b.particles(19, 4);
        for (int i = 0; i < count; ++i) {
            const auto hash = f.hash(i + 88);
            const float t = f.cycle(i, 5);
            const auto prev = path(c, sat(f.pre - t * .36f));
            const int side = pick(hash, 29) - 14;
            b.dot(prev.x, prev.y + scale(side, t), i % 2 ? p.pale : p.mid, scale(225, 1.f - t),
                  i % 3 ? 1 : 2);
        }
    }
}
} // namespace recipes

// Useful for light sources and particle attachments. Returns the centre
// of the leading projectile, including the return path of the sun disc.
inline Position position(const Cue& c) {
    const auto* e = lookup(c.kind);
    if (!e || e->pack != Pack::projectiles || !detail::valid_cue(c) || c.age_ms >= e->time.end_ms ||
        (c.age_ms > e->time.impact_ms && c.kind != Kind::disc)) {
        return {};
    }
    const detail::Frame f(c, *e);
    const bool back = f.t > 0;
    auto tip = recipes::path(c, back ? 1.f - f.life : f.pre);
    if (back) {
        tip.y += detail::scale(37, detail::pulse(1.f - f.life));
    }
    if (c.mirror) {
        tip.x = -tip.x;
    }
    return tip;
}
[[nodiscard]] inline Sample sample(std::span<Mark> dst, const Cue& c, Budget budget = {}) {
    return detail::render<Pack::projectiles>(dst, c, budget, recipes::paint);
}
} // namespace rift::fx::library::projectiles
