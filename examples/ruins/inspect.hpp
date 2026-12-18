#pragma once
#include "app.hpp"
#include <cstdio>
#include <rift/agent.hpp>

namespace ruins {
// Game and framework snapshots are separate contracts. The game owns the
// meaning of inventory and health. Agents can still use ui.controls on its own.
struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 512> bytes{};
    const char* read(const App& app, float scale) {
        const auto& m = app.model;
        const int prefix =
            std::snprintf(bytes.data(), 512,
                          "{\"schema\":1,\"page\":\"%s\",\"hero\":%d,\"foe\":%d,\"turns\":%d,"
                          "\"energy\":%d,\"ward\":%s,\"equipped\":\"%s\",\"selected\":\"%s\","
                          "\"count\":%u,\"effect\":\"%s\",\"remaining\":%u,\"ui\":",
                          page_name(m.page), m.hero, m.foe, m.turns, m.focus, m.ward ? "true" : "false",
                          items[m.equipped].key, items[m.selected].key, unsigned(m.counts[m.selected]),
                          m.effect(), m.effect_ms);
        if (prefix < 0 || prefix >= 510) {
            return nullptr;
        }
        const auto json = rift::agent::inspect(
            app.ui, scale, std::span<char>(bytes).subspan(size_t(prefix), rift::agent::snapshot_bytes));
        if (json.empty()) {
            return nullptr;
        }
        const size_t end = size_t(prefix) + json.size();
        bytes[end] = '}';
        bytes[end + 1] = 0;
        return bytes.data();
    }
};
} // namespace ruins
