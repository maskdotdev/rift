#include "project.hpp"
#include <cstdio>

namespace project {
using namespace rift;
const char* Snapshot::read(const App& app, float scale) {
    const auto& m = app.model;
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    const auto n = std::snprintf(
        bytes.data(), 510,
        R"({"schema":1,"effect":"%s","subject":"%s","color":"%s","time":%u,"effect_ms":%u,"age":%u,)"
        R"("casts":%u,"aim":[%u,%u],"lights":%s,"water":%s,"original":%s,"paused":%s,"ui":)",
        effects[size_t(m.effect)].id, subjects[m.subject].id, colors[m.color].id, m.ms, m.effect_ms,
        m.age, m.casts, m.x, m.y, flag(m.lights), flag(m.water), flag(m.original), flag(m.paused));
    if (n < 0 || n >= 510) {
        return nullptr;
    }
    const auto json =
        agent::inspect(app.ui, scale, std::span(bytes).subspan(size_t(n), agent::snapshot_bytes));
    if (json.empty()) {
        return nullptr;
    }
    const auto end = size_t(n) + json.size();
    bytes[end] = '}';
    bytes[end + 1] = '\0';
    return bytes.data();
}
} // namespace project
