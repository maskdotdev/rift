#include "project.hpp"
#include <cstdio>

namespace project {
namespace {
const char* truth(bool b) {
    return b ? "true" : "false";
}
} // namespace
const char* Snapshot::read(const App& app, float scale) {
    const auto& m = app.model;
    const auto n =
        std::snprintf(bytes.data(), 510,
                      R"({"schema":1,"time":%u,"companion":"%s","aura":"%s","lighting":%s,"water":%s,)"
                      R"("paused":%s,"compare":%s,"hidden":%s,"casts":%u,"aim":[%u,%u],"age":%u,"ui":)",
                      m.ms, companions[m.companion], effects[m.aura], truth(m.light), truth(m.water),
                      truth(m.paused), truth(m.compare), truth(m.hidden), m.casts, m.x, m.y, m.age);
    if (n < 0 || n >= 510) {
        return nullptr;
    }
    const auto state = rift::agent::inspect(
        app.ui, scale, std::span(bytes).subspan(size_t(n), rift::agent::snapshot_bytes));
    if (state.empty()) {
        return nullptr;
    }
    const auto last = size_t(n) + state.size();
    bytes[last] = '}';
    bytes[last + 1] = '\0';
    return bytes.data();
}
} // namespace project
